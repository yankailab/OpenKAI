#include "w_WebGLIM.h"
#include "WebAssets.h"

#include <boost/asio/post.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/websocket.hpp>

#include "../../../Instance/InstanceMgr.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <unordered_map>
#include <unordered_set>

namespace kai
{
	namespace net = boost::asio;
	namespace beast = boost::beast;
	namespace ws = beast::websocket;

	namespace webglim
	{
		template <class Session>
		static void completeHello(const std::shared_ptr<Session> &self, const beast::error_code &ec)
		{
			if (ec)
			{
				return self->close();
			}
			self->m_writing = false;
			self->send();
		}

		template <class State>
		static void upgradeStream(const std::shared_ptr<State> &state, beast::tcp_stream &stream,
		                          HttpServer::Request &request)
		{
			if (request.target() != "/stream/glim")
			{
				auto socket = std::make_shared<beast::tcp_stream>(std::move(stream));
				auto response = std::make_shared<beast::http::response<beast::http::string_body>>(
				    beast::http::status::not_found, request.version());
				response->body() = "Unknown GLIM stream";
				response->prepare_payload();
				socket->expires_after(std::chrono::seconds(5));
				beast::http::async_write(*socket, *response,
				                         [socket, response](beast::error_code, size_t)
				                         {
				                         });
				return;
			}
			if (state->m_clients >= state->m_limit)
			{
				return;
			}
			auto session = std::make_shared<typename State::Session>(state, std::move(stream));
			state->m_sessions[session.get()] = session;
			session->accept(std::move(request));
		}

		template <class Session>
		static void handleRead(const std::shared_ptr<Session> &self, beast::error_code &ec)
		{
			if (ec)
			{
				return self->close();
			}
			const auto cmd =
				beast::buffers_to_string(self->m_input.data());
			self->m_input.consume(self->m_input.size());
			if (!self->m_socket.got_text())
			{
				return self->close();
			}
			if (cmd == "start")
			{
				self->m_enabled = true;
			}
			else if (cmd == "pause")
			{
				self->m_enabled = false;
			}
			else if (cmd == "next")
			{
				self->m_awaitingAck = false;
			}
			else
			{
				return self->close();
			}
			self->send();
			self->read();
		}

		template <class State>
		static void notifySessions(const std::shared_ptr<State> &state)
		{
			{
				std::lock_guard<std::mutex> lock(state->m_mutex);
				state->m_notification = false;
			}
			for (auto it = state->m_sessions.begin(); it != state->m_sessions.end();)
			{
				if (auto session = it->second.lock())
				{
					++it;
					session->send();
				}
				else
				{
					it = state->m_sessions.erase(it);
				}
			}
		}

		struct Stream::State : std::enable_shared_from_this<State>
		{
			struct Session;
			State(net::io_context &io, std::string hello, size_t limit)
			    : m_io(io), m_hello(std::move(hello)), m_limit(limit)
			{
			}

			net::io_context &m_io;
			const std::string m_hello;
			const size_t m_limit;
			std::atomic<size_t> m_clients{0};
			std::mutex m_mutex;
			std::vector<d_PCLMap::Submap> m_submaps;
			uint64_t m_session = 0;
			uint64_t m_tStamp = 0;
			bool m_haveData = false;
			bool m_notification = false;
			std::unordered_map<Session *, std::weak_ptr<Session>> m_sessions;

			struct Session : std::enable_shared_from_this<Session>
			{
				struct Delivered
				{
					bool m_announced = false;
					size_t m_points = 0;
					std::array<double, 16> m_pose{};
					uint64_t m_tStamp = 0;
					size_t m_totalPoints = 0;
				};

				Session(std::shared_ptr<State> state, beast::tcp_stream stream)
				    : m_state(std::move(state)), m_socket(std::move(stream))
				{
					++m_state->m_clients;
				}

				~Session()
				{
					--m_state->m_clients;
				}

				void close()
				{
					if (m_closed)
					{
						return;
					}
					m_closed = true;
					m_state->m_sessions.erase(this);
					beast::error_code ignored;
					beast::get_lowest_layer(m_socket).socket().close(ignored);
				}

				void accept(HttpServer::Request request)
				{
					m_socket.set_option(ws::stream_base::timeout{
					    std::chrono::seconds(10), std::chrono::seconds(30), true});
					m_socket.read_message_max(4096);
					m_socket.write_buffer_bytes(65536);
					m_socket.async_accept(request,
					                      [self = shared_from_this()](beast::error_code ec)
					                      {
						                      if (ec)
						                      {
							                      return self->close();
						                      }
						                      self->m_socket.text(true);
						                      self->m_socket.async_write(
						                          net::buffer(self->m_state->m_hello),
						                          [self](beast::error_code ec, size_t)
						                          {
							                          completeHello(self, ec);
						                          });
						                      self->read();
					                      });
				}

				void read()
				{
					m_socket.async_read(m_input,
					                    [self = shared_from_this()](beast::error_code ec, size_t)
					                    {
						                    handleRead(self, ec);
					                    });
				}

				void write(bool binary)
				{
					m_writing = m_awaitingAck = true;
					m_socket.binary(binary);
					m_socket.async_write(net::buffer(m_sending),
					                     [self = shared_from_this()](beast::error_code ec, size_t)
					                     {
						                     self->m_writing = false;
						                     if (ec)
						                     {
							                     return self->close();
						                     }
						                     self->send();
					                     });
				}

				void text(const json &message)
				{
					const auto value = message.dump();
					m_sending.assign(value.begin(), value.end());
					write(false);
				}

				void u32(size_t at, uint32_t value)
				{
					for (size_t i = 0; i < 4; ++i)
					{
						m_sending[at + i] = static_cast<uint8_t>(value >> (8 * i));
					}
				}

				void u64(size_t at, uint64_t value)
				{
					for (size_t i = 0; i < 8; ++i)
					{
						m_sending[at + i] = static_cast<uint8_t>(value >> (8 * i));
					}
				}

				bool needsReset() const
				{
					if (m_tStamp == m_state->m_tStamp)
					{
						return false;
					}
					size_t found = 0;
					for (const auto &submap : m_state->m_submaps)
					{
						const auto entry = m_delivered.find(submap.m_id);
						if (entry == m_delivered.end())
						{
							continue;
						}
						if (entry->second.m_tStamp != submap.m_tStamp ||
						    entry->second.m_totalPoints != submap.m_points.size())
						{
							return true;
						}
						++found;
					}
					return found != m_delivered.size();
				}

				void send()
				{
					if (m_closed || m_writing || !m_enabled || m_awaitingAck)
					{
						return;
					}
					std::lock_guard<std::mutex> lock(m_state->m_mutex);
					if (!m_state->m_haveData)
					{
						return;
					}
					if (!m_haveSession || m_session != m_state->m_session || needsReset())
					{
						m_haveSession = true;
						m_session = m_state->m_session;
						m_tStamp = m_state->m_tStamp;
						m_cursor = 0;
						m_delivered.clear();
						return text({{"type", "reset"},
						             {"session", std::to_string(m_session)},
						             {"mapTimestampNs", std::to_string(m_tStamp)}});
					}
					if (m_tStamp != m_state->m_tStamp)
					{
						m_tStamp = m_state->m_tStamp;
						m_cursor = 0;
					}
					for (; m_cursor < m_state->m_submaps.size(); ++m_cursor)
					{
						const auto &submap = m_state->m_submaps[m_cursor];
						auto &sent = m_delivered[submap.m_id];
						const size_t total = submap.m_points.size();
						std::array<double, 16> pose;
						std::copy_n(submap.m_pose.data(), 16, pose.begin());
						if (!sent.m_announced)
						{
							sent.m_announced = true;
							sent.m_tStamp = submap.m_tStamp;
							sent.m_totalPoints = total;
							sent.m_pose = pose;
							return text({{"type", "submap"},
							             {"session", std::to_string(m_session)},
							             {"mapTimestampNs", std::to_string(m_tStamp)},
							             {"id", std::to_string(submap.m_id)},
							             {"timestampNs", std::to_string(submap.m_tStamp)},
							             {"pointCount", total},
							             {"pose", pose}});
						}
						if (sent.m_pose != pose)
						{
							sent.m_pose = pose;
							return text({{"type", "pose"},
							             {"session", std::to_string(m_session)},
							             {"mapTimestampNs", std::to_string(m_tStamp)},
							             {"id", std::to_string(submap.m_id)},
							             {"pose", pose}});
						}
						if (sent.m_points < total)
						{
							const uint32_t count =
							    static_cast<uint32_t>(std::min(
							        total - sent.m_points, static_cast<size_t>(kMaxChunkPoints)));
							m_sending.resize(kHeaderBytes + static_cast<size_t>(count) * 12);
							u32(0, kMagic);
							u32(4, kVersion);
							u32(8, 1);
							u32(12, kHeaderBytes);
							u64(16, m_session);
							u64(24, submap.m_id);
							u64(32, submap.m_tStamp);
							u32(40, static_cast<uint32_t>(total));
							u32(44, static_cast<uint32_t>(sent.m_points));
							u32(48, count);
							u32(52, 0);
							for (size_t i = 0; i < count; ++i)
							{
								const float *pPoint = submap.m_points[sent.m_points + i].data();
								for (size_t axis = 0; axis < 3; ++axis)
								{
									uint32_t bits;
									std::memcpy(&bits, pPoint + axis, sizeof(bits));
									u32(kHeaderBytes + i * 12 + axis * 4, bits);
								}
							}
							sent.m_points += count;
							return write(true);
						}
					}
				}

				std::shared_ptr<State> m_state;
				ws::stream<beast::tcp_stream, false> m_socket;
				beast::flat_buffer m_input{4096};
				std::vector<uint8_t> m_sending;
				std::unordered_map<uint64_t, Delivered> m_delivered;
				uint64_t m_session = 0;
				uint64_t m_tStamp = 0;
				size_t m_cursor = 0;
				bool m_haveSession = false;
				bool m_writing = true;
				bool m_enabled = false;
				bool m_awaitingAck = false;
				bool m_closed = false;
			};
		};

		Stream::Stream(net::io_context &io, std::string hello, size_t maxClients)
		    : m_state(std::make_shared<State>(io, std::move(hello), maxClients))
		{
		}

		Stream::~Stream() = default;

		HttpServer::Upgrade Stream::upgradeHandler()
		{
			return [state = m_state](beast::tcp_stream stream, HttpServer::Request request)
			{
				upgradeStream(state, stream, request);
			};
		}

		void Stream::publish(std::vector<d_PCLMap::Submap> submaps, uint64_t session,
		                     uint64_t timestamp)
		{
			std::unordered_set<uint64_t> ids;
			for (const auto &submap : submaps)
			{
				if (!ids.insert(submap.m_id).second || !submap.m_pose.matrix().allFinite() ||
				    submap.m_points.size() > kMaxSubmapPoints)
				{
					throw std::runtime_error("Invalid or oversized GLIM submap descriptor");
				}
			}
			std::lock_guard<std::mutex> lock(m_state->m_mutex);
			m_state->m_submaps = std::move(submaps);
			m_state->m_session = session;
			m_state->m_tStamp = timestamp;
			m_state->m_haveData = true;
			if (m_state->m_notification)
			{
				return;
			}
			m_state->m_notification = true;
			net::post(m_state->m_io,
			          [state = m_state]
			          {
				          notifySessions(state);
			          });
		}

		size_t Stream::nClient() const
		{
			return m_state->m_clients.load();
		}

		void Stream::stop()
		{
			while (!m_state->m_sessions.empty())
			{
				auto it = m_state->m_sessions.begin();
				if (auto session = it->second.lock())
				{
					session->close();
				}
				else
				{
					m_state->m_sessions.erase(it);
				}
			}
			std::lock_guard<std::mutex> lock(m_state->m_mutex);
			m_state->m_submaps.clear();
			m_state->m_haveData = false;
		}
	}

	w_WebGLIM::w_WebGLIM()
	{
		// GLIM uses the dedicated accumulating-submap transport.
	}

	w_WebGLIM::~w_WebGLIM()
	{
		stop();
	}

	bool w_WebGLIM::loadConfig(void)
	{
		IF_F(!w_GeometryViewerBase::loadConfig());
		const json &config = *m_pJ;
		jKv(config, "host", m_host);
		jKv(config, "port", m_port);
		jKv(config, "webRoot", m_root);
		jKv(config, "nClientMax", m_maxClients);
		jKv(config, "bAutoBound", m_autoBound);
		jKv(config, "bShowGrid", m_showGrid);
		jKv(config, "matPointSize", m_pointSize);
		jKv<float>(config, "vBgCol", m_background);
		IF_Le_F(m_port < 1 || m_port > 65535 || m_maxClients < 1 || m_maxClients > 64,
		        "Invalid GLIM viewer port/client limit");
		IF_Le_F(!m_background.allFinite() || !std::isfinite(m_pointSize) || m_pointSize <= 0,
		        "Invalid GLIM viewer style");
		if (!std::filesystem::is_directory(m_root) && !config.contains("webRoot"))
		{
			std::error_code ec;
			auto exe = std::filesystem::read_symlink("/proc/self/exe", ec);
			if (!ec)
			{
				m_root = (exe.parent_path() / "html/viewer/w_GLIM").string();
			}
		}
		IF_Le_F(!std::filesystem::is_regular_file(
		    std::filesystem::path(m_root) / "vendor/three.module.min.js"),
		    "GLIM viewer assets not found: " + m_root);
		return true;
	}

	bool w_WebGLIM::saveConfig(bool bExport)
	{
		IF_F(!w_GeometryViewerBase::saveConfig(false));

		json &config = *m_pJ;
		config["host"] = m_host;
		config["port"] = m_port;
		config["webRoot"] = m_root;
		config["nClientMax"] = m_maxClients;
		config["matPointSize"] = m_pointSize;
		config["bAutoBound"] = m_autoBound;
		config["bShowGrid"] = m_showGrid;
		config["vBgCol"] = {m_background.x(), m_background.y(), m_background.z(), m_background.w()};

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_WebGLIM::link(InstanceMgr *pM)
	{
		IF_F(!w_GeometryViewerBase::link(pM));
		const json &config = *m_pJ;
		string source;
		jKv(config, "d_PCLMapIn", source);
		m_pPCLMapin =
		    dynamic_cast<d_PCLMap *>(static_cast<d_DataObjBase *>(pM->findDataObject(source)));
		IF_Le_F(!m_pPCLMapin, "d_PCLMap viewer source not found: " + source);
		return true;
	}

	bool w_WebGLIM::start()
	{
		IF_F(m_running || !m_pT || !m_pPCLMapin);
		m_http = std::make_unique<HttpServer>();
		m_stream = std::make_unique<webglim::Stream>(m_http->context(), hello(), m_maxClients);
		m_tStamp = UINT64_MAX;
		m_paused = false;
		m_running = true;
		m_pT->run();
		try
		{
			m_worker = std::thread(
			    [this]
			    {
				    update();
			    });
		}
		catch (const std::exception &cause)
		{
			stop();
			LOG_E(cause.what());
			return false;
		}
		return true;
	}

	void w_WebGLIM::stop()
	{
		{
			std::lock_guard<std::mutex> lock(m_waitMutex);
			m_running = false;
		}
		m_wakeup.notify_all();
		if (m_worker.joinable())
		{
			m_worker.join();
		}
		if (m_http)
		{
			m_http->stop();
		}
		if (m_stream)
		{
			m_stream->stop();
		}
		// Destroy pending IO handlers while their state and HttpServer still exist.
		m_http.reset();
		m_stream.reset();
		if (m_pT)
		{
			m_pT->stop();
		}
	}

	void w_WebGLIM::pause()
	{
		m_paused = true;
	}

	void w_WebGLIM::resume()
	{
		m_paused = false;
	}

	void w_WebGLIM::console(void *console)
	{
		w_GeometryViewerBase::console(console);
	}

	void w_WebGLIM::update()
	{
		bool listening = false;
		while (m_running)
		{
			if (!listening)
			{
				std::string error;
				listening =
				    m_http->start(m_host, static_cast<uint16_t>(m_port), m_root,
				                  m_stream->upgradeHandler(),
				                  &error,
				                  32, webviewer::commonAssets(m_root));
				if (!listening)
				{
					LOG_E("HTTP initialization failed; retrying: " + error);
					std::unique_lock<std::mutex> lock(m_waitMutex);
					m_wakeup.wait_for(lock, std::chrono::seconds(1),
					                  [this]
					                  {
						                  return !m_running;
					                  });
					continue;
				}
				LOG_I("WebGLIM: http://" + m_host + ":" + i2str(m_port) + "/");
			}
			const auto deadline =
			    std::chrono::steady_clock::now() +
			    std::chrono::microseconds(static_cast<int64_t>(1000000 / m_pT->getTargetFPS()));
			if (!m_paused)
			{
				try
				{
					publish();
				}
				catch (const std::exception &cause)
				{
					LOG_E(string("GLIM stream: ") + cause.what());
				}
			}
			std::unique_lock<std::mutex> lock(m_waitMutex);
			m_wakeup.wait_until(lock, deadline,
			                    [this]
			                    {
				                    return !m_running;
			                    });
		}
	}

	void w_WebGLIM::publish()
	{
		if (m_pPCLMapin->getTstamp() == m_tStamp)
		{
			return;
		}
		std::vector<d_PCLMap::Submap> submaps;
		uint64_t session;
		const uint64_t timestamp = m_pPCLMapin->get(submaps, session);
		m_stream->publish(std::move(submaps), session, timestamp);
		m_tStamp = timestamp;
	}

	std::string w_WebGLIM::hello() const
	{
		return json{{"type", "hello"},
		            {"protocol", "openkai.glim"},
		            {"version", webglim::kVersion},
		            {"stream", "glim"},
		            {"maxSubmapPoints", webglim::kMaxSubmapPoints},
		            {"maxChunkPoints", webglim::kMaxChunkPoints},
		            {"autoBound", m_autoBound},
		            {"showGrid", m_showGrid},
		            {"pointSize", m_pointSize},
		            {"background", {m_background.x(), m_background.y(), m_background.z()}},
		            {"camera",
		             {{"eye", {m_camPose.m_vEye.x(), m_camPose.m_vEye.y(), m_camPose.m_vEye.z()}},
		              {"target",
		               {m_camPose.m_vLookAt.x(), m_camPose.m_vLookAt.y(), m_camPose.m_vLookAt.z()}},
		              {"up", {m_camPose.m_vUp.x(), m_camPose.m_vUp.y(), m_camPose.m_vUp.z()}},
		              {"type", m_camProj.m_type},
		              {"fov", m_camProj.m_fov},
		              {"near", std::max(0.001f, m_camProj.m_vNF.x())},
		              {"far", m_camProj.m_vNF.y() == FLT_MAX ? 1000000.f : m_camProj.m_vNF.y()},
		              {"lr", {m_camProj.m_vLR.x(), m_camProj.m_vLR.y()}},
		              {"bt", {m_camProj.m_vBT.x(), m_camProj.m_vBT.y()}}}}}
		    .dump();
	}
}
