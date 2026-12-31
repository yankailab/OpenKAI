#ifndef OPENKAI_UI_VIEWER_WEB_W_WEB_GLIM_H
#define OPENKAI_UI_VIEWER_WEB_W_WEB_GLIM_H

#include "../../../Universe/Geometry/w_GeometryViewerBase.h"
#include "WebGLIMProtocol.h"

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <cstdint>
#include <memory>
#include <string>

namespace kai
{
	class w_WebGLIM : public w_GeometryViewerBase
	{
	public:
		w_WebGLIM();
		~w_WebGLIM() override;
		bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		bool link(InstanceMgr *pM) override;
		bool start() override;
		void stop() override;
		void pause() override;
		void resume() override;

		bool bRun() override
		{
			return m_running;
		}

		bool bRunning() override
		{
			return m_running && !m_paused;
		}

		bool bStopped() override
		{
			return !m_running;
		}

		void console(void *console) override;

	private:
		void update() override;
		void publish();
		std::string hello() const;

		d_PCLMap *m_pPCLMapin = nullptr;
		std::string m_host = "0.0.0.0";
		std::string m_root = "html/viewer/w_GLIM";
		int m_port = 8080;
		int m_maxClients = 8;
		float m_pointSize = 2;
		Vector4f m_background{0.035f, 0.045f, 0.065f, 1};
		bool m_autoBound = true;
		bool m_showGrid = true;
		uint64_t m_tStamp = UINT64_MAX;
		std::unique_ptr<HttpServer> m_http;
		std::unique_ptr<webglim::Stream> m_stream;
		std::thread m_worker;
		std::atomic<bool> m_running{false};
		std::atomic<bool> m_paused{false};
		std::mutex m_waitMutex;
		std::condition_variable m_wakeup;
	};
}
#endif
