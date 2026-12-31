// w_ImGuiSelectableOctGrid.h
// Created on: Jun 4, 2026
// Author: Codex

#ifndef OPENKAI_UI_VIEWER_IM_GUI_W_IM_GUI_SELECTABLE_OCT_GRID_H
#define OPENKAI_UI_VIEWER_IM_GUI_W_IM_GUI_SELECTABLE_OCT_GRID_H

#include "../../../Universe/Geometry/w_GeometryViewerBase.h"
#include "ImGuiBackend.h"
#include "../SelectableOctGridSources.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

struct ImDrawList;
struct ImDrawCmd;

namespace kai
{
	class ImGuiGLRenderer;

	struct IMGUI_VIEWER_POINT
	{
		Vector3f m_vP = Vector3f::Zero();
		Vector3f m_vC{0, 0, 0};
	};

	struct IMGUI_VIEWER_LINE
	{
		Vector3f m_vA = Vector3f::Zero();
		Vector3f m_vB = Vector3f::Zero();
		Vector3f m_vC{0, 0, 0};
	};

	struct IMGUI_VIEWER_BOX
	{
		template <typename F>
		void forEachEdge(F draw) const
		{
			Vector3f vertices[8];
			for (unsigned i = 0; i < 8; ++i)
			{
				vertices[i] = Vector3f(m_vCenter.x() + (i & 4 ? 0.5f : -0.5f) * m_vSize.x(),
				                       m_vCenter.y() + (i & 2 ? 0.5f : -0.5f) * m_vSize.y(),
				                       m_vCenter.z() + (i & 1 ? 0.5f : -0.5f) * m_vSize.z());
			}
			for (unsigned i = 0; i < 8; ++i)
			{
				for (unsigned bit : {1u, 2u, 4u})
				{
					if (!(i & bit))
					{
						draw(vertices[i], vertices[i | bit]);
					}
				}
			}
		}

		UUID128 m_id = 0;
		Vector3f m_vCenter = Vector3f::Zero();
		Vector3f m_vSize = Vector3f::Zero();
		Vector4f m_vC{0, 0, 0, 1};
	};

	struct IMGUI_VIEWER_GEOMETRY
	{
		vector<IMGUI_VIEWER_POINT> m_vP;
		vector<IMGUI_VIEWER_LINE> m_vL;
	};

	// Render snapshot: values only, no module pointers or source configuration.
	struct IMGUI_VIEWER_OBJ
	{
		const vector<IMGUI_VIEWER_POINT> &points(void) const;
		const vector<IMGUI_VIEWER_LINE> &lines(void) const;
		void clearGeometry(void);

		string m_name;

		float m_matPointSize = 2.0;
		float m_matLineWidth = 1.0;
		Vector4f m_matCol = {1, 1, 1, 1};

		std::shared_ptr<const IMGUI_VIEWER_GEOMETRY> m_geometry;
		SELECTABLE_OCTGRID_HEADER m_gridHeader;
		vector<IMGUI_VIEWER_BOX> m_vBox;
	};

	class w_ImGuiSelectableOctGrid : public w_GeometryViewerBase
	{
	public:
		w_ImGuiSelectableOctGrid();
		virtual ~w_ImGuiSelectableOctGrid() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;

		virtual void resetCamPose(void) override;
		virtual void setCamPose(const GVIEWER_CAM_POSE &camPose) override;
		virtual GVIEWER_CAM_POSE getCamPose(void) override;
		virtual void setCamProj(const GVIEWER_CAM_PROJ &camProj) override;
		virtual GVIEWER_CAM_PROJ getCamProj(void) override;

	protected:
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_ImGuiSelectableOctGrid *>(pInstance))->update();
			return nullptr;
		}

		virtual void updateAllGeometries(void) override;
		virtual void updateCamProj(void) override;
		virtual void updateCamPose(void) override;

		virtual void updateUI(void);

		static void *getUpdateUI(void *pInstance)
		{
			(static_cast<w_ImGuiSelectableOctGrid *>(pInstance))->updateUI();
			return nullptr;
		}

		void drawUI(void);
		void drawScene(const Vector2f &vCanvasPos, const Vector2f &vCanvasSize);
		void drawStatusPanel(void);
		void drawGrid(const Vector2f &vCanvasPos, const Vector2f &vCanvasSize);
		void updateCameraControl(const Vector2f &vCanvasSize);
		void drawSceneCPU(const Vector2f &vCanvasPos, const Vector2f &vCanvasSize);
		void drawSceneGL(const Vector2f &vCanvasPos, const Vector2f &vCanvasSize);
		void renderSceneGL(const Vector2f &vCanvasPos, const Vector2f &vCanvasSize);
		static void drawSceneGLCallback(const ImDrawList *pParentList, const ImDrawCmd *pCmd);

		struct GeometryCache
		{
			vector<GEOMETRY_POINT> m_points;
			uint64_t m_tPoints = 0;
			vector<GEOMETRY_LINE> m_lines;
			uint64_t m_tLines = 0;
			std::shared_ptr<const IMGUI_VIEWER_GEOMETRY> m_geometry;
			uint64_t m_tFirstVisible = UINT64_MAX;
		};

		bool collectGeometry(const VIEWER_GEOMETRY_SOURCE &source, GeometryCache &cache,
		                     IMGUI_VIEWER_OBJ &object, uint64_t expiry);
		void collectCells(const VIEWER_GRID_SOURCE &source, IMGUI_VIEWER_OBJ *pObj,
		                  uint64_t expiry);
		void copySnapshot(vector<IMGUI_VIEWER_OBJ> *pVgo);

		bool projectPoint(const Vector3f &vP,
		                  const Vector2f &vCanvasPos,
		                  const Vector2f &vCanvasSize,
		                  Vector2f *pVscreen,
		                  float *pDepth);
		void getCameraBasis(Vector3f *pForward, Vector3f *pRight, Vector3f *pUp);
		void orbit(float dYaw, float dPitch);
		void pan(float dx, float dy, const Vector2f &vCanvasSize);
		void zoom(float delta);
		bool camBound(void);

		void snapshotLock(void);
		void snapshotUnlock(void);

	protected:
		SelectableOctGridSources m_sources;
		vector<GeometryCache> m_vGeometryCache;
		vector<IMGUI_VIEWER_OBJ> m_vBuildGO;
		vector<IMGUI_VIEWER_OBJ> m_vDrawGO;
		SELECTABLE_OCTGRID_CELLS m_cells;
		int m_nCbuf = 100000;

		ImGuiBackend *m_pBackend = nullptr;
		ImGuiGLRenderer *m_pGLRenderer = nullptr;
		w_Thread *m_pTui = nullptr;
		pthread_mutex_t m_snapshotMutex;

		bool m_bShowPanel = true;
		bool m_bShowGrid = true;
		bool m_bAutoBound = true;
		float m_sMove = 0.01;
		float m_sOrbit = 0.008;
		float m_sZoom = 0.1;
		float m_pointScale = 1.0;
		float m_lineScale = 1.0;
		Vector4f m_vBgCol = Vector4f::Zero();

		bool m_bGpuRender = true;
		unsigned long long m_snapshotVersion = 0;
		size_t m_nDrawObjects = 0;
		size_t m_nDrawPoints = 0;
		size_t m_nDrawLines = 0;
		Vector2f m_vGLCanvasPos = Vector2f::Zero();
		Vector2f m_vGLCanvasSize = Vector2f::Zero();
	};
}

#endif
