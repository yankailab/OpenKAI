#ifndef OPENKAI_UI_VIEWER_WEB_W_WEB_SELECTABLE_OCT_GRID_H
#define OPENKAI_UI_VIEWER_WEB_W_WEB_SELECTABLE_OCT_GRID_H

#include "../../../Universe/Geometry/w_GeometryViewerBase.h"
#include "../SelectableOctGridSources.h"
#include "WebGeometryCache.h"

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <memory>
#include <thread>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace kai
{
	class HttpServer;
	class WebSocketStream;

	class w_WebSelectableOctGrid : public w_GeometryViewerBase
	{
	public:
		w_WebSelectableOctGrid();
		~w_WebSelectableOctGrid() override;
		bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		bool link(InstanceMgr *pM) override;
		bool start() override;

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
			webselectableoctgrid::Type m_type = webselectableoctgrid::Type::Points;
			std::unique_ptr<WebSocketStream> m_transport;
			std::vector<std::shared_ptr<std::vector<uint8_t>>> m_buffers;
			std::vector<WebGeometryCache> m_geometry;
			bool m_bPublished = false;
			uint32_t m_sequence = 0;
			std::atomic<size_t> m_bytes{0};
		};

		bool includes(const VIEWER_GEOMETRY_SOURCE &object, webselectableoctgrid::Type type) const;
		void collectCells(const VIEWER_GRID_SOURCE &object, std::vector<uint8_t> &frame,
		                  uint32_t id, uint64_t expiry);
		void publish(Stream &stream);
		std::string hello(webselectableoctgrid::Type type) const;

		std::string m_host = "0.0.0.0";
		std::string m_root = "html/viewer/w_SelectableOctGrid";
		int m_port = 8080;
		int m_maxClients = 8;
		int m_nCbuf = 100000;
		SELECTABLE_OCTGRID_CELLS m_cells;
		Vector4f m_background{0.035f, 0.045f, 0.065f, 1};
		bool m_autoBound = true;
		bool m_showGrid = true;
		SelectableOctGridSources m_sources;
		std::unique_ptr<HttpServer> m_http;
		std::array<Stream, 3> m_streams;
		std::thread m_worker;
		std::atomic<bool> m_running{false};
		std::atomic<bool> m_paused{false};
		std::mutex m_waitMutex;
		std::condition_variable m_wakeup;
	};
}
#endif
