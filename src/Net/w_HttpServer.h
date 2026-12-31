#ifndef OPENKAI_NET_W_HTTP_SERVER_H
#define OPENKAI_NET_W_HTTP_SERVER_H

#include "../Base/w_ModuleBase.h"

#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>
#include <string>

namespace kai
{
	class HttpServer;

	// JSON-configurable static files, served by HttpServer's own IO worker.
	class w_HttpServer : public w_ModuleBase
	{
	public:
		w_HttpServer();
		~w_HttpServer() override;
		bool loadConfig() override;
		bool saveConfig(bool bExport) override;
		bool start() override;
		void stop() override;
		bool bRun() override;
		bool bRunning() override;
		bool bStopped() override;

	private:
		void update() override;

		string m_host = "127.0.0.1";
		string m_root = "html";
		int m_port = 80;
		int m_maxClients = 32;
		std::unique_ptr<HttpServer> m_http;
		std::thread m_worker;
		std::atomic<bool> m_running{false};
		std::mutex m_waitMutex;
		std::condition_variable m_wakeup;
	};
}
#endif
