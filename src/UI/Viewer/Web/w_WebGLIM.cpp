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
		struct Stream::State : std::enable_shared_from_this<State>
		{
			struct Session;
			net::io_context &io;
			const std::string hello;
			const size_t limit;
			std::atomic<size_t> clients{0};
			std::mutex mutex;
			std::vector<d_PCLMap::Submap> m_submaps;
			uint64_t m_session = 0;
			uint64_t m_tStamp = 0;
			bool m_haveData = false;
			bool notification = false;
			std::unordered_map<Session *, std::weak_ptr<Session>> sessions;
			State(net::io_context &i, std::string h, size_t n) : io(i), hello(std::move(h)), limit(n) {}

			struct Session : std::enable_shared_from_this<Session>
			{
				struct Delivered
				{
					bool announced = false;
					size_t points = 0;
					std::array<double, 16> pose{};
					uint64_t m_tStamp = 0;
					size_t m_totalPoints = 0;
				};
				std::shared_ptr<State> state;
				ws::stream<beast::tcp_stream, false> socket;
				beast::flat_buffer input{4096};
				std::vector<uint8_t> sending;
				std::unordered_map<uint64_t, Delivered> delivered;
				uint64_t session = 0;
				uint64_t m_tStamp = 0;
				size_t cursor = 0;
				bool haveSession = false, writing = true, enabled = false, awaitingAck = false, closed = false;

				Session(std::shared_ptr<State> s, beast::tcp_stream stream)
					: state(std::move(s)), socket(std::move(stream)) { ++state->clients; }
				~Session() { --state->clients; }
				void close()
				{
					if (closed) return;
					closed = true;
					state->sessions.erase(this);
					beast::error_code ignored;
					beast::get_lowest_layer(socket).socket().close(ignored);
				}
				void accept(HttpServer::Request request)
				{
					socket.set_option(ws::stream_base::timeout{std::chrono::seconds(10), std::chrono::seconds(30), true});
					socket.read_message_max(4096);
					socket.write_buffer_bytes(65536);
					socket.async_accept(request, [self = shared_from_this()](beast::error_code ec) {
						if (ec) return self->close();
						self->socket.text(true);
						self->socket.async_write(net::buffer(self->state->hello), [self](beast::error_code ec, size_t) {
							if (ec) return self->close();
							self->writing = false;
							self->send();
						});
						self->read();
					});
				}
				void read()
				{
					socket.async_read(input, [self = shared_from_this()](beast::error_code ec, size_t) {
						if (ec) return self->close();
						const auto cmd = beast::buffers_to_string(self->input.data());
						self->input.consume(self->input.size());
						if (!self->socket.got_text()) return self->close();
						if (cmd == "start") self->enabled = true;
						else if (cmd == "pause") self->enabled = false;
						else if (cmd == "next") self->awaitingAck = false;
						else return self->close();
						self->send();
						self->read();
					});
				}
				void write(bool binary)
				{
					writing = awaitingAck = true;
					socket.binary(binary);
					socket.async_write(net::buffer(sending), [self = shared_from_this()](beast::error_code ec, size_t) {
						self->writing = false;
						if (ec) return self->close();
						self->send();
					});
				}
				void text(const json &message)
				{
					const auto value = message.dump();
					sending.assign(value.begin(), value.end());
					write(false);
				}
				void u32(size_t at, uint32_t value)
				{
					for (size_t i = 0; i < 4; ++i) sending[at + i] = uint8_t(value >> (8 * i));
				}
				void u64(size_t at, uint64_t value)
				{
					for (size_t i = 0; i < 8; ++i) sending[at + i] = uint8_t(value >> (8 * i));
				}
				bool needsReset() const
				{
					if (m_tStamp == state->m_tStamp)
					{
						return false;
					}
					size_t found = 0;
					for (const auto &submap : state->m_submaps)
					{
						const auto entry = delivered.find(submap.m_id);
						if (entry == delivered.end())
						{
							continue;
						}
						if (entry->second.m_tStamp != submap.m_tStamp || entry->second.m_totalPoints != submap.m_points.size())
						{
							return true;
						}
						++found;
					}
					return found != delivered.size();
				}

				void send()
				{
					if (closed || writing || !enabled || awaitingAck) return;
					std::lock_guard<std::mutex> lock(state->mutex);
					if (!state->m_haveData)
					{
						return;
					}
					if (!haveSession || session != state->m_session || needsReset())
					{
						haveSession = true;
						session = state->m_session;
						m_tStamp = state->m_tStamp;
						cursor = 0;
						delivered.clear();
						return text({{"type", "reset"}, {"session", std::to_string(session)}, {"mapTimestampNs", std::to_string(m_tStamp)}});
					}
					if (m_tStamp != state->m_tStamp)
					{
						m_tStamp = state->m_tStamp;
						cursor = 0;
					}
					for (; cursor < state->m_submaps.size(); ++cursor)
					{
						const auto &submap = state->m_submaps[cursor];
						auto &sent = delivered[submap.m_id];
						const size_t total = submap.m_points.size();
						std::array<double, 16> pose;
						std::copy_n(submap.m_pose.data(), 16, pose.begin());
						if (!sent.announced)
						{
							sent.announced = true;
							sent.m_tStamp = submap.m_tStamp;
							sent.m_totalPoints = total;
							sent.pose = pose;
							return text({{"type", "submap"}, {"session", std::to_string(session)}, {"mapTimestampNs", std::to_string(m_tStamp)},
								{"id", std::to_string(submap.m_id)}, {"timestampNs", std::to_string(submap.m_tStamp)},
								{"pointCount", total}, {"pose", pose}});
						}
						if (sent.pose != pose)
						{
							sent.pose = pose;
							return text({{"type", "pose"}, {"session", std::to_string(session)}, {"mapTimestampNs", std::to_string(m_tStamp)},
								{"id", std::to_string(submap.m_id)}, {"pose", pose}});
						}
						if (sent.points < total)
						{
							const uint32_t count = uint32_t(std::min(total - sent.points, size_t(MaxChunkPoints)));
							sending.resize(HeaderBytes + size_t(count) * 12);
							u32(0, Magic); u32(4, Version); u32(8, 1); u32(12, HeaderBytes);
							u64(16, session); u64(24, submap.m_id); u64(32, submap.m_tStamp);
							u32(40, uint32_t(total)); u32(44, uint32_t(sent.points)); u32(48, count); u32(52, 0);
							for (size_t i = 0; i < count; ++i)
							{
								const float *p = submap.m_points[sent.points + i].data();
								for (size_t axis = 0; axis < 3; ++axis)
								{
									uint32_t bits;
									std::memcpy(&bits, p + axis, sizeof(bits));
									u32(HeaderBytes + i * 12 + axis * 4, bits);
								}
							}
							sent.points += count;
							return write(true);
						}
					}
				}
			};
		};

		Stream::Stream(net::io_context &io, std::string hello, size_t maxClients)
			: m_state(std::make_shared<State>(io, std::move(hello), maxClients)) {}
		Stream::~Stream() = default;
		HttpServer::Upgrade Stream::upgradeHandler()
		{
			return [state = m_state](beast::tcp_stream stream, HttpServer::Request request) {
				if (request.target() != "/stream/glim")
				{
					auto socket = std::make_shared<beast::tcp_stream>(std::move(stream));
					auto response = std::make_shared<beast::http::response<beast::http::string_body>>(beast::http::status::not_found, request.version());
					response->body() = "Unknown GLIM stream";
					response->prepare_payload();
					socket->expires_after(std::chrono::seconds(5));
					beast::http::async_write(*socket, *response, [socket, response](beast::error_code, size_t) {});
					return;
				}
				if (state->clients >= state->limit) return;
				auto session = std::make_shared<State::Session>(state, std::move(stream));
				state->sessions[session.get()] = session;
				session->accept(std::move(request));
			};
		}
		void Stream::publish(std::vector<d_PCLMap::Submap> submaps, uint64_t session, uint64_t timestamp)
		{
			std::unordered_set<uint64_t> ids;
			for (const auto &submap : submaps)
			{
				if (!ids.insert(submap.m_id).second || !submap.m_pose.matrix().allFinite() ||
					submap.m_points.size() > MaxSubmapPoints)
				{
					throw std::runtime_error("Invalid or oversized GLIM submap descriptor");
				}
			}
			std::lock_guard<std::mutex> lock(m_state->mutex);
			m_state->m_submaps = std::move(submaps);
			m_state->m_session = session;
			m_state->m_tStamp = timestamp;
			m_state->m_haveData = true;
			if (m_state->notification) return;
			m_state->notification = true;
			net::post(m_state->io, [state = m_state] {
				{
					std::lock_guard<std::mutex> lock(state->mutex);
					state->notification = false;
				}
				for (auto it = state->sessions.begin(); it != state->sessions.end();)
				{
					if (auto session = it->second.lock()) { ++it; session->send(); }
					else it = state->sessions.erase(it);
				}
			});
		}
		size_t Stream::nClient() const { return m_state->clients.load(); }
		void Stream::stop()
		{
			while (!m_state->sessions.empty())
			{
				auto it = m_state->sessions.begin();
				if (auto session = it->second.lock()) session->close();
				else m_state->sessions.erase(it);
			}
			std::lock_guard<std::mutex> lock(m_state->mutex);
			m_state->m_submaps.clear();
			m_state->m_haveData = false;
		}
	}

	w_WebGLIM::w_WebGLIM()
	{
		// GLIM uses the dedicated accumulating-submap transport.
	}
	w_WebGLIM::~w_WebGLIM() { stop(); }
	bool w_WebGLIM::loadConfig(void)
	{
		IF_F(!w_GeometryViewerBase::loadConfig());
		const json &j = *m_pJ;
		jKv(j, "host", m_host); jKv(j, "port", m_port);
		jKv(j, "webRoot", m_root); jKv(j, "nClientMax", m_maxClients);
		jKv(j, "bAutoBound", m_autoBound); jKv(j, "bShowGrid", m_showGrid);
		jKv(j, "matPointSize", m_pointSize); jKv<float>(j, "vBgCol", m_background);
		IF_Le_F(m_port < 1 || m_port > 65535 || m_maxClients < 1 || m_maxClients > 64, "Invalid GLIM viewer port/client limit");
		IF_Le_F(!m_background.allFinite() || !std::isfinite(m_pointSize) || m_pointSize <= 0, "Invalid GLIM viewer style");
		if (!std::filesystem::is_directory(m_root) && !j.contains("webRoot"))
		{
			std::error_code ec;
			auto exe = std::filesystem::read_symlink("/proc/self/exe", ec);
			if (!ec) m_root = (exe.parent_path() / "html/viewer/w_GLIM").string();
		}
		IF_Le_F(!std::filesystem::is_regular_file(std::filesystem::path(m_root) / "vendor/three.module.min.js"), "GLIM viewer assets not found: " + m_root);
		return true;
	}

	bool w_WebGLIM::saveConfig(bool bExport)
	{
		IF_F(!w_GeometryViewerBase::saveConfig(false));

		json &j = *m_pJ;
		j["host"] = m_host;
		j["port"] = m_port;
		j["webRoot"] = m_root;
		j["nClientMax"] = m_maxClients;
		j["matPointSize"] = m_pointSize;
		j["bAutoBound"] = m_autoBound;
		j["bShowGrid"] = m_showGrid;
		j["vBgCol"] = {m_background.x(), m_background.y(), m_background.z(), m_background.w()};

		IF__(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_WebGLIM::link(InstanceMgr *pM)
	{
		IF_F(!w_GeometryViewerBase::link(pM));
		const json &j = *m_pJ;
		string source;
		jKv(j, "d_PCLMapIn", source);
		m_pPCLmapin = dynamic_cast<d_PCLMap *>(static_cast<d_DataObjBase *>(pM->findDataObject(source)));
		IF_Le_F(!m_pPCLmapin, "d_PCLMap viewer source not found: " + source);
		return true;
	}
	std::string w_WebGLIM::hello() const
	{
		return json{{"type", "hello"}, {"protocol", "openkai.glim"}, {"version", webglim::Version}, {"stream", "glim"},
			{"maxSubmapPoints", webglim::MaxSubmapPoints}, {"maxChunkPoints", webglim::MaxChunkPoints},
			{"autoBound", m_autoBound}, {"showGrid", m_showGrid}, {"pointSize", m_pointSize},
			{"background", {m_background.x(), m_background.y(), m_background.z()}},
			{"camera", {{"eye", {m_camPose.m_vEye.x(), m_camPose.m_vEye.y(), m_camPose.m_vEye.z()}},
				{"target", {m_camPose.m_vLookAt.x(), m_camPose.m_vLookAt.y(), m_camPose.m_vLookAt.z()}},
				{"up", {m_camPose.m_vUp.x(), m_camPose.m_vUp.y(), m_camPose.m_vUp.z()}},
				{"type", m_camProj.m_type}, {"fov", m_camProj.m_fov},
				{"near", std::max(0.001f, m_camProj.m_vNF.x())}, {"far", m_camProj.m_vNF.y() == FLT_MAX ? 1000000.f : m_camProj.m_vNF.y()},
				{"lr", {m_camProj.m_vLR.x(), m_camProj.m_vLR.y()}}, {"bt", {m_camProj.m_vBT.x(), m_camProj.m_vBT.y()}}}}}.dump();
	}
	bool w_WebGLIM::start()
	{
		IF_F(m_running || !m_pT || !m_pPCLmapin);
		m_http = std::make_unique<HttpServer>();
		m_stream = std::make_unique<webglim::Stream>(m_http->context(), hello(), m_maxClients);
		m_tStamp = UINT64_MAX;
		m_paused = false;
		m_running = true;
		m_pT->run();
		try
		{
			m_worker = std::thread([this] { update(); });
		}
		catch (const std::exception &e) { stop(); LOG_E(e.what()); return false; }
		return true;
	}
	void w_WebGLIM::update()
	{
		bool listening = false;
		while (m_running)
		{
			if (!listening)
			{
				std::string error;
				listening = m_http->start(m_host, uint16_t(m_port), m_root, m_stream->upgradeHandler(), &error,
					32, webviewer::commonAssets(m_root));
				if (!listening)
				{
					LOG_E("HTTP initialization failed; retrying: " + error);
					std::unique_lock<std::mutex> lock(m_waitMutex);
					m_wakeup.wait_for(lock, std::chrono::seconds(1), [this] { return !m_running; });
					continue;
				}
				LOG_I("WebGLIM: http://" + m_host + ":" + i2str(m_port) + "/");
			}
			const auto deadline = std::chrono::steady_clock::now() + std::chrono::microseconds(int64_t(1000000 / m_pT->getTargetFPS()));
			if (!m_paused)
			{
				try { publish(); }
				catch (const std::exception &e) { LOG_E(string("GLIM stream: ") + e.what()); }
			}
			std::unique_lock<std::mutex> lock(m_waitMutex);
			m_wakeup.wait_until(lock, deadline, [this] { return !m_running; });
		}
	}
	void w_WebGLIM::publish()
	{
		if (m_pPCLmapin->getTstamp() == m_tStamp)
		{
			return;
		}
		std::vector<d_PCLMap::Submap> submaps;
		uint64_t session;
		const uint64_t timestamp = m_pPCLmapin->get(submaps, session);
		m_stream->publish(std::move(submaps), session, timestamp);
		m_tStamp = timestamp;
	}

	void w_WebGLIM::stop()
	{
		{
			std::lock_guard<std::mutex> lock(m_waitMutex);
			m_running = false;
		}
		m_wakeup.notify_all();
		if (m_worker.joinable()) m_worker.join();
		if (m_http) m_http->stop();
		if (m_stream) m_stream->stop();
		// Destroy pending IO handlers while their state and HttpServer still exist.
		m_http.reset();
		m_stream.reset();
		if (m_pT) m_pT->stop();
	}
	void w_WebGLIM::pause() { m_paused = true; }
	void w_WebGLIM::resume() { m_paused = false; }
	void w_WebGLIM::console(void *console)
	{
		w_GeometryViewerBase::console(console);
	}
}
