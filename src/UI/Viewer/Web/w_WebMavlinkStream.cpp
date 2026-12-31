#include "w_WebMavlinkStream.h"
#include "WebAssets.h"
#include "WebMavlinkProtocol.h"
#include "../../../IO/WebSocketStream.h"
#include "../../w_Console.h"

#include <chrono>
#include <filesystem>

namespace kai
{
	w_WebMavlinkStream::w_WebMavlinkStream() : m_http(new HttpServer)
	{
	}

	w_WebMavlinkStream::~w_WebMavlinkStream()
	{
		stop();
	}

	bool w_WebMavlinkStream::loadConfig()
	{
		stop();
		IF_F(!w_ModuleBase::loadConfig());
		const json &config = *m_pJ;
		jKv(config, "host", m_host);
		jKv(config, "port", m_port);
		jKv(config, "webRoot", m_root);
		jKv(config, "modelsRoot", m_modelsRoot);
		jKv(config, "d_MavlinkStreamIn", m_streamName);
		jKv(config, "nClientMax", m_maxClients);
		jKv(config, "staleAfterMs", m_staleAfterMs);
		if (config.contains("scene"))
		{
			m_scene = config["scene"];
		}
		IF_Le_F(!m_scene.is_object(), "scene must be a JSON object");
		IF_Le_F(m_port < 1 || m_port > 65535 || m_maxClients < 1 || m_maxClients > 64,
		        "Invalid viewer port/client limit");
		IF_Le_F(m_staleAfterMs < 100 || m_staleAfterMs > 3600000,
		        "staleAfterMs must be 100..3600000");
		IF_Le_F(m_pT->getTargetFPS() > 100, "MAVLink viewer polling FPS must be 1..100");
		if (!std::filesystem::is_directory(m_root) && !config.contains("webRoot"))
		{
			std::error_code ec;
			auto exe = std::filesystem::read_symlink("/proc/self/exe", ec);
			if (!ec)
			{
				m_root = (exe.parent_path() / "html/viewer/mavlink").string();
			}
		}
		IF_Le_F(!std::filesystem::is_regular_file(std::filesystem::path(m_root) / "index.html"),
		        "Viewer index.html not found in webRoot: " + m_root);
		return true;
	}

	bool w_WebMavlinkStream::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));
		json &config = *m_pJ;
		config["host"] = m_host;
		config["port"] = m_port;
		config["webRoot"] = m_root;
		config["modelsRoot"] = m_modelsRoot;
		config["d_MavlinkStreamIn"] = m_streamName;
		config["nClientMax"] = m_maxClients;
		config["staleAfterMs"] = m_staleAfterMs;
		config["scene"] = m_scene;
		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_WebMavlinkStream::link(InstanceMgr *pM)
	{
		IF_F(!w_ModuleBase::link(pM));
		m_pMavStreamin = dynamic_cast<d_MavlinkStream *>(
		    static_cast<d_DataObjBase *>(pM->findDataObject(m_streamName)));
		IF_Le_F(!m_pMavStreamin, "d_MavlinkStream not found: " + m_streamName);
		return true;
	}

	bool w_WebMavlinkStream::start()
	{
		IF_F(m_running || !check());
		m_paused = false;
		m_sequence = 0;
		// HttpServer owns a single-use io_context; destroy transport references first.
		m_transport.reset();
		m_http.reset(new HttpServer);
		m_transport.reset(new WebSocketStream(m_http->context(),
		                                      webmavlink::hello(m_scene, m_staleAfterMs).dump(),
		                                      m_maxClients, WebSocketStream::Mode::TextPush));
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

	bool w_WebMavlinkStream::check()
	{
		return m_pMavStreamin && w_ModuleBase::check();
	}

	void w_WebMavlinkStream::stop()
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
		m_http->stop();
		if (m_transport)
		{
			m_transport->stop();
		}
		if (m_pT)
		{
			m_pT->stop();
		}
	}

	void w_WebMavlinkStream::pause()
	{
		m_paused = true;
	}

	void w_WebMavlinkStream::resume()
	{
		m_paused = false;
	}

	void w_WebMavlinkStream::console(void *pConsole)
	{
		w_ModuleBase::console(pConsole);
		if (pConsole)
		{
			static_cast<w_Console *>(pConsole)->addMsg(
			    "MAVLink clients: " +
			std::to_string(m_transport ? m_transport->nClient() : 0) +
			    ", frame bytes: " + std::to_string(m_frameBytes.load()));
		}
	}

	void w_WebMavlinkStream::update()
	{
		auto mounts = webviewer::commonAssets(m_root);
		std::error_code ec;
		if (!m_modelsRoot.empty() && std::filesystem::is_directory(m_modelsRoot, ec))
		{
			mounts.emplace_back("/models", m_modelsRoot);
		}
		else
		{
			LOG_I("MAVLink map/model directory unavailable: " + m_modelsRoot);
		}
		bool listening = false;
		while (m_running)
		{
			if (!listening)
			{
				std::string error;
				listening = m_http->start(
				    m_host, static_cast<uint16_t>(m_port), m_root,
				    WebSocketStream::routes({{webmavlink::kEndpoint, m_transport.get()}}), &error,
				    32, mounts);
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
				LOG_I("WebMavlinkStream: http://" + m_host + ":" + i2str(m_port) + "/");
			}
			const auto deadline = std::chrono::steady_clock::now() +
			                      std::chrono::microseconds(1000000 / m_pT->getTargetFPS());
			if (!m_paused && m_transport->nClient())
			{
				try
				{
					publish();
				}
				catch (const std::exception &cause)
				{
					LOG_E(string("MAVLink viewer: ") + cause.what());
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

	void w_WebMavlinkStream::publish()
	{
		const auto unixTimeMs = std::chrono::duration_cast<std::chrono::milliseconds>(
		                            std::chrono::system_clock::now().time_since_epoch()).count();
		const auto payload = webmavlink::telemetry(
		    *m_pMavStreamin, ++m_sequence, getTns(), unixTimeMs, m_staleAfterMs)
		                         .dump(-1, ' ', false, json::error_handler_t::replace);
		auto frame = std::make_shared<std::vector<uint8_t>>(payload.begin(), payload.end());
		m_frameBytes = frame->size();
		m_transport->publish(frame);
	}
}
