#include "w_HttpServer.h"
#include "HttpServer.h"

#include <filesystem>

namespace kai
{
	w_HttpServer::w_HttpServer() = default;

	w_HttpServer::~w_HttpServer()
	{
		stop();
	}

	bool w_HttpServer::loadConfig()
	{
		stop();
		IF_F(!w_ModuleBase::loadConfig());
		const json &config = *m_pJ;
		jKv(config, "host", m_host);
		jKv(config, "port", m_port);
		jKv(config, "webRoot", m_root);
		jKv(config, "nClientMax", m_maxClients);
		IF_Le_F(m_port < 1 || m_port > 65535 || m_maxClients < 1 || m_maxClients > 64,
		        "Invalid HTTP port/client limit");
		std::error_code error;
		IF_Le_F(!std::filesystem::is_directory(m_root, error), "HTTP webRoot not found: " + m_root);
		return true;
	}

	bool w_HttpServer::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));
		json &config = *m_pJ;
		config["host"] = m_host;
		config["port"] = m_port;
		config["webRoot"] = m_root;
		config["nClientMax"] = m_maxClients;
		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_HttpServer::start()
	{
		IF_F(m_running || !check());
		// HttpServer is single-use; create a fresh worker after each stop.
		m_http = std::make_unique<HttpServer>();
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

	void w_HttpServer::stop()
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
		m_http.reset();
		w_ModuleBase::stop();
	}

	bool w_HttpServer::bRun()
	{
		return m_running;
	}

	bool w_HttpServer::bRunning()
	{
		return m_running;
	}

	bool w_HttpServer::bStopped()
	{
		return !m_running;
	}

	void w_HttpServer::update()
	{
		while (m_running)
		{
			std::string error;
			if (m_http->start(m_host, static_cast<uint16_t>(m_port), m_root, {}, &error,
			                  m_maxClients))
			{
				LOG_I("HttpServer: http://" + m_host + ":" + i2str(m_port) + "/");
				std::unique_lock<std::mutex> lock(m_waitMutex);
				m_wakeup.wait(lock,
				              [this]
				              {
					              return !m_running;
				              });
				break;
			}
			LOG_E("HTTP initialization failed; retrying: " + error);
			std::unique_lock<std::mutex> lock(m_waitMutex);
			m_wakeup.wait_for(lock, std::chrono::seconds(1),
			                  [this]
			                  {
				                  return !m_running;
			                  });
		}
	}
}
