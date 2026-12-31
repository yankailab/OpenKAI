#ifndef OpenKAI_src_UI_Viewer_Web__WebGeometry_H_
#define OpenKAI_src_UI_Viewer_Web__WebGeometry_H_

#include "../../../Universe/Geometry/w_GeometryViewerBase.h"
#include "WebGeometryCache.h"
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <memory>
#include <thread>

namespace kai
{
	class HttpServer;
	class WebSocketStream;

	class _WebGeometry : public w_GeometryViewerBase
	{
	public:
		_WebGeometry();
		~_WebGeometry() override;
		bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		bool link(InstanceMgr *pM) override;
		bool start() override;
		bool bRun() override { return m_running; }
		bool bRunning() override { return m_running && !m_paused; }
		bool bStopped() override { return !m_running; }
		void stop() override;
		void pause() override;
		void resume() override;
		void console(void *pConsole) override;

	protected:
		void updateAllGeometries() override;

	private:
		void update() override;
		struct Stream
		{
			webselectableoctgrid::Type type = webselectableoctgrid::Type::Points;
			std::unique_ptr<WebSocketStream> transport;
			std::vector<std::shared_ptr<std::vector<uint8_t>>> buffers;
			std::vector<WebGeometryCache> m_geometry;
			bool m_bPublished = false;
			uint32_t sequence = 0;
			std::atomic<size_t> bytes{0};
		};

		bool includes(const VIEWER_GEOMETRY_SOURCE &source, webselectableoctgrid::Type type) const;
		void publish(Stream &stream);
		std::string hello(webselectableoctgrid::Type type) const;

		std::string m_host = "0.0.0.0", m_root = "html/viewer/_GeometryBase";
		int m_port = 8080, m_maxClients = 8;

		Vector4f m_background{0.035f, 0.045f, 0.065f, 1};
		bool m_autoBound = true, m_showGrid = true;

		SelectableOctGridSources m_sources;
		std::unique_ptr<HttpServer> m_http;
		std::array<Stream, 2> m_streams;

		std::thread m_worker;
		std::atomic<bool> m_running{false}, m_paused{false};
		std::mutex m_waitMutex;
		std::condition_variable m_wakeup;
	};
}
#endif
