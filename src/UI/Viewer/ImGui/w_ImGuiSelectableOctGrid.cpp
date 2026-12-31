// w_ImGuiSelectableOctGrid.cpp
// Created on: Jun 4, 2026
// Author: Codex

#include "w_ImGuiSelectableOctGrid.h"
#include "../../../Universe/Grid/w_SelectableOctGridPCL.h"

#include "ImGuiGLRenderer.h"
#include "imgui.h"

#include <algorithm>
#include <cfloat>
#include <cmath>

#if defined(OKAI_IMGUI_RENDERER_OPENGLES) || defined(OKAI_IMGUI_RENDERER_OPENGL)
#define OKAI_IMGUI_VIEWER_GL 1
#endif

namespace kai
{
	static float vDot(const Vector3f &a, const Vector3f &b)
	{
		return a.dot(b);
	}

	static Vector3f vCross(const Vector3f &a, const Vector3f &b)
	{
		return a.cross(b);
	}

	static Vector3f vNorm(const Vector3f &v)
	{
		float l = sqrt(vDot(v, v));
		if (l <= 1e-6)
		{
			return Vector3f(0, 0, 0);
		}

		return v / l;
	}

	static bool bFinite(const Vector3f &v)
	{
		IF_F(!std::isfinite(v.x()));
		IF_F(!std::isfinite(v.y()));
		IF_F(!std::isfinite(v.z()));

		return true;
	}

	static Vector3f visibleColor(Vector3f color, const Vector4f &matCol)
	{
		if (color.x() <= 0.0f && color.y() <= 0.0f && color.z() <= 0.0f)
		{
			return matCol.head<3>();
		}

		return color;
	}

	static ImU32 colU32(const Vector3f &color)
	{
		return IM_COL32(static_cast<int>(std::clamp(color.x(), 0.0f, 1.0f) * 255.0f),
		                static_cast<int>(std::clamp(color.y(), 0.0f, 1.0f) * 255.0f),
		                static_cast<int>(std::clamp(color.z(), 0.0f, 1.0f) * 255.0f), 255);
	}

	static ImU32 colU32(const Vector4f &color, float alphaScale = 1.0)
	{
		return IM_COL32(
		    static_cast<int>(std::clamp(color.x(), 0.0f, 1.0f) * 255.0f),
		    static_cast<int>(std::clamp(color.y(), 0.0f, 1.0f) * 255.0f),
		    static_cast<int>(std::clamp(color.z(), 0.0f, 1.0f) * 255.0f),
		    static_cast<int>(std::clamp(std::isfinite(color.w()) ? color.w() : 1.f, 0.f, 1.f) *
		                     std::clamp(std::isfinite(alphaScale) ? alphaScale : 1.f, 0.f, 1.f) *
		                     255.0f));
	}

	const vector<IMGUI_VIEWER_POINT> &IMGUI_VIEWER_OBJ::points(void) const
	{
		static const vector<IMGUI_VIEWER_POINT> empty;
		return m_geometry ? m_geometry->m_vP : empty;
	}

	const vector<IMGUI_VIEWER_LINE> &IMGUI_VIEWER_OBJ::lines(void) const
	{
		static const vector<IMGUI_VIEWER_LINE> empty;
		return m_geometry ? m_geometry->m_vL : empty;
	}

	void IMGUI_VIEWER_OBJ::clearGeometry(void)
	{
		m_geometry.reset();
		m_vBox.clear();
	}

	static void expandBounds(Vector3f &vMin, Vector3f &vMax, bool &bFound, const Vector3f &point)
	{
		if (!bFinite(point))
		{
			return;
		}

		vMin.x() = std::min(vMin.x(), point.x());
		vMin.y() = std::min(vMin.y(), point.y());
		vMin.z() = std::min(vMin.z(), point.z());
		vMax.x() = std::max(vMax.x(), point.x());
		vMax.y() = std::max(vMax.y(), point.y());
		vMax.z() = std::max(vMax.z(), point.z());
		bFound = true;
	}

	w_ImGuiSelectableOctGrid::w_ImGuiSelectableOctGrid()
	{
		m_vBgCol = Vector4f(0.05, 0.055, 0.06, 1.0);
		m_vGLCanvasPos = Vector2f(0, 0);
		m_vGLCanvasSize = Vector2f(1, 1);

		pthread_mutex_init(&m_snapshotMutex, nullptr);
	}

	w_ImGuiSelectableOctGrid::~w_ImGuiSelectableOctGrid()
	{
		if (m_pTui)
		{
			m_pTui->stop();
		}

		if (m_pBackend)
		{
			m_pBackend->shutdown();
			DEL(m_pBackend);
		}

		DEL(m_pGLRenderer);
		DEL(m_pTui);
		pthread_mutex_destroy(&m_snapshotMutex);
	}

	bool w_ImGuiSelectableOctGrid::loadConfig(void)
	{
		IF_F(!this->w_GeometryViewerBase::loadConfig());
		const json &config = *m_pJ;
		jKv(config, "nCbuf", m_nCbuf);
		IF_Le_F(m_nCbuf < 0, "Invalid nCbuf");

		jKv(config, "bShowPanel", m_bShowPanel);
		jKv(config, "bShowGrid", m_bShowGrid);
		jKv(config, "bAutoBound", m_bAutoBound);
		jKv(config, "sMove", m_sMove);
		jKv(config, "sOrbit", m_sOrbit);
		jKv(config, "sZoom", m_sZoom);
		jKv(config, "pointScale", m_pointScale);
		jKv(config, "lineScale", m_lineScale);
		jKv<float>(config, "vBgCol", m_vBgCol);
		jKv(config, "bGpuRender", m_bGpuRender);

		DEL(m_pTui);
		m_pTui = createThread(jK(*m_pJ, "threadUI"), "threadUI");
		NULL_F(m_pTui);

		return true;
	}

	bool w_ImGuiSelectableOctGrid::saveConfig(bool bExport)
	{
		IF_F(!w_GeometryViewerBase::saveConfig(false));

		json &config = *m_pJ;
		config["nCbuf"] = m_nCbuf;
		config["bShowPanel"] = m_bShowPanel;
		config["bShowGrid"] = m_bShowGrid;
		config["bAutoBound"] = m_bAutoBound;
		config["sMove"] = m_sMove;
		config["sOrbit"] = m_sOrbit;
		config["sZoom"] = m_sZoom;
		config["pointScale"] = m_pointScale;
		config["lineScale"] = m_lineScale;
		config["vBgCol"] = {m_vBgCol.x(), m_vBgCol.y(), m_vBgCol.z(), m_vBgCol.w()};
		config["bGpuRender"] = m_bGpuRender;

		IF_F(m_pTui && !m_pTui->saveConfig(false));

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_ImGuiSelectableOctGrid::link(InstanceMgr *pM)
	{
		IF_F(!this->w_GeometryViewerBase::link(pM));
		const json &config = *m_pJ;

		string error;
		IF_Le_F(!m_sources.link(config, pM, m_nPbuf, m_nLbuf, m_nCbuf, error), error);

		NULL_F(m_pTui);

		return true;
	}

	bool w_ImGuiSelectableOctGrid::start(void)
	{
		NULL_F(m_pT);
		IF_F(!m_pT->startThread(getUpdate, this));

		NULL_F(m_pTui);
		IF_F(!m_pTui->startThread(getUpdateUI, this));

		return true;
	}

	bool w_ImGuiSelectableOctGrid::check(void)
	{
		IF_F(!this->w_GeometryViewerBase::check());
		NULL_F(m_pTui);

		return true;
	}

	void w_ImGuiSelectableOctGrid::resetCamPose(void)
	{
		this->w_GeometryViewerBase::resetCamPose();
	}

	void w_ImGuiSelectableOctGrid::setCamPose(const GVIEWER_CAM_POSE &camPose)
	{
		this->w_GeometryViewerBase::setCamPose(camPose);
	}

	GVIEWER_CAM_POSE w_ImGuiSelectableOctGrid::getCamPose(void)
	{
		return this->w_GeometryViewerBase::getCamPose();
	}

	void w_ImGuiSelectableOctGrid::setCamProj(const GVIEWER_CAM_PROJ &camProj)
	{
		this->w_GeometryViewerBase::setCamProj(camProj);
	}

	GVIEWER_CAM_PROJ w_ImGuiSelectableOctGrid::getCamProj(void)
	{
		return this->w_GeometryViewerBase::getCamProj();
	}

	void w_ImGuiSelectableOctGrid::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			updateAllGeometries();
		}
	}

	void w_ImGuiSelectableOctGrid::updateAllGeometries(void)
	{
		if (!w_GeometryViewerBase::check())
		{
			return;
		}
		m_vBuildGO.clear();
		m_vBuildGO.reserve(m_sources.m_vGeometry.size() + m_sources.m_vGrid.size());
		m_vGeometryCache.resize(m_sources.m_vGeometry.size());
		const uint64_t now = getTns();
		const uint64_t expiry = m_dTexpire && now > m_dTexpire ? now - m_dTexpire : 0;
		size_t nPoints = 0;
		size_t nLines = 0;
		bool changed = false;
		for (size_t sourceIdx = 0; sourceIdx < m_sources.m_vGeometry.size(); ++sourceIdx)
		{
			const auto &source = m_sources.m_vGeometry[sourceIdx];
			if (!source.m_bVisible)
			{
				continue;
			}
			IMGUI_VIEWER_OBJ object;
			object.m_name = source.m_name;
			object.m_matCol = source.m_matCol;
			object.m_matPointSize = source.m_matPointSize;
			object.m_matLineWidth = source.m_matLineWidth;
			changed =
			    collectGeometry(source, m_vGeometryCache[sourceIdx], object, expiry) || changed;
			nPoints += object.points().size();
			nLines += object.lines().size();
			m_vBuildGO.push_back(std::move(object));
		}
		for (const auto &source : m_sources.m_vGrid)
		{
			if (!source.m_bVisible)
			{
				continue;
			}
			IMGUI_VIEWER_OBJ object;
			object.m_name = source.m_name;
			object.m_matCol = source.m_matCol;
			object.m_matLineWidth = source.m_matLineWidth;
			collectCells(source, &object, expiry);
			nLines += object.m_vBox.size() * 12;
			m_vBuildGO.push_back(std::move(object));
			changed = true;
		}
		if (!changed)
		{
			return;
		}

		snapshotLock();
		m_vDrawGO.swap(m_vBuildGO);
		m_nDrawObjects = m_vDrawGO.size();
		m_nDrawPoints = nPoints;
		m_nDrawLines = nLines;
		m_snapshotVersion++;
		snapshotUnlock();
	}

	void w_ImGuiSelectableOctGrid::updateCamProj(void)
	{
		IF_(!this->w_GeometryViewerBase::check());

		if (m_camProj.m_fov < 1.0f)
		{
			m_camProj.m_fov = 1.0f;
		}
	}

	void w_ImGuiSelectableOctGrid::updateCamPose(void)
	{
		IF_(!this->w_GeometryViewerBase::check());

		if (m_camPose.m_vUp.norm() <= 1e-6)
		{
			m_camPose.m_vUp = Vector3f(0, 1, 0);
		}
	}

	void w_ImGuiSelectableOctGrid::updateUI(void)
	{
		m_pBackend = createImGuiBackend();
		if (!m_pBackend ||
		    !m_pBackend->init(this->getName(), m_vWinSize.x(), m_vWinSize.y(), m_bFullScreen))
		{
			if (m_pBackend)
			{
				m_pBackend->shutdown();
				DEL(m_pBackend);
			}

			if (m_pT)
			{
				m_pT->stop();
			}
			if (m_pTui)
			{
				m_pTui->stop();
			}
			return;
		}

		while (m_pTui->bRun() && !m_pBackend->bClose())
		{
			m_pTui->autoFPS();
			m_pBackend->beginFrame();
			drawUI();

			float clearColor[4] = {m_vBgCol.x(), m_vBgCol.y(), m_vBgCol.z(), m_vBgCol.w()};
			m_pBackend->endFrame(clearColor);
		}

		if (m_pGLRenderer)
		{
			m_pGLRenderer->release();
		}
		m_pBackend->shutdown();
		DEL(m_pBackend);

		if (m_pT)
		{
			m_pT->stop();
		}
		if (m_pTui)
		{
			m_pTui->stop();
		}
	}

	void w_ImGuiSelectableOctGrid::drawUI(void)
	{
		ImGuiViewport *pViewport = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(pViewport->WorkPos);
		ImGui::SetNextWindowSize(pViewport->WorkSize);

		ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration |
		                         ImGuiWindowFlags_NoMove |
		                         ImGuiWindowFlags_NoSavedSettings |
		                         ImGuiWindowFlags_NoBringToFrontOnFocus |
		                         ImGuiWindowFlags_NoNavFocus;

		ImGui::Begin("OpenKAI ImGui 3D Viewer", nullptr, flags);

		ImVec2 canvasPos = ImGui::GetCursorScreenPos();
		ImVec2 canvasSize = ImGui::GetContentRegionAvail();
		canvasSize.x = std::max(canvasSize.x, 1.0f);
		canvasSize.y = std::max(canvasSize.y, 1.0f);

		ImGui::InvisibleButton("viewer_canvas", canvasSize,
		                       ImGuiButtonFlags_MouseButtonLeft |
		                           ImGuiButtonFlags_MouseButtonMiddle |
		                           ImGuiButtonFlags_MouseButtonRight);
		updateCameraControl(Vector2f(canvasSize.x, canvasSize.y));
		drawScene(Vector2f(canvasPos.x, canvasPos.y), Vector2f(canvasSize.x, canvasSize.y));
		ImGui::End();

		if (m_bShowPanel)
		{
			drawStatusPanel();
		}
	}

	void w_ImGuiSelectableOctGrid::drawScene(const Vector2f &vCanvasPos,
	                                         const Vector2f &vCanvasSize)
	{
		ImDrawList *pDraw = ImGui::GetWindowDrawList();
		ImVec2 p0(vCanvasPos.x(), vCanvasPos.y());
		ImVec2 p1(vCanvasPos.x() + vCanvasSize.x(), vCanvasPos.y() + vCanvasSize.y());
		pDraw->AddRectFilled(p0, p1, colU32(m_vBgCol));
		pDraw->PushClipRect(p0, p1, true);

		if (m_bAutoBound && camBound())
		{
			m_bAutoBound = false;
		}

		if (m_bShowGrid)
		{
			drawGrid(vCanvasPos, vCanvasSize);
		}

#if defined(OKAI_IMGUI_VIEWER_GL)
		if (m_bGpuRender)
		{
			drawSceneGL(vCanvasPos, vCanvasSize);
		}
		else
		{
			drawSceneCPU(vCanvasPos, vCanvasSize);
		}
#else
		drawSceneCPU(vCanvasPos, vCanvasSize);
#endif

		pDraw->PopClipRect();
	}

	void w_ImGuiSelectableOctGrid::drawStatusPanel(void)
	{
		ImGui::SetNextWindowPos(ImVec2(12, 12), ImGuiCond_Once);
		ImGui::SetNextWindowSize(ImVec2(320, 0), ImGuiCond_Once);
		ImGui::Begin("Viewer", &m_bShowPanel, ImGuiWindowFlags_AlwaysAutoResize);
		ImGui::Text("Backend: %s", getImGuiBackendName());
		ImGui::Text("Update: %.1f FPS", m_pT ? m_pT->getFPS() : 0.0f);
		ImGui::Text("UI: %.1f FPS", m_pTui ? m_pTui->getFPS() : 0.0f);

		snapshotLock();
		const size_t nGO = m_nDrawObjects;
		const size_t nP = m_nDrawPoints;
		const size_t nL = m_nDrawLines;
		snapshotUnlock();

		ImGui::Text("Render: %s",
		            (m_bGpuRender && m_pGLRenderer && m_pGLRenderer->bReady()) ? "GPU" : "CPU");
		ImGui::Text("Geometry: %zu", nGO);
		ImGui::Text("Points: %zu", nP);
		ImGui::Text("Lines: %zu", nL);
		ImGui::Separator();

		if (ImGui::Button("Reset camera"))
		{
			resetCamPose();
		}
		ImGui::SameLine();
		if (ImGui::Button("Auto bound"))
		{
			camBound();
		}

		ImGui::Checkbox("Grid", &m_bShowGrid);
		ImGui::SliderFloat("Point scale", &m_pointScale, 0.25, 8.0);
		ImGui::SliderFloat("Line scale", &m_lineScale, 0.25, 8.0);
		ImGui::ColorEdit4("Background", m_vBgCol.data());
		ImGui::End();
	}

	void w_ImGuiSelectableOctGrid::drawGrid(const Vector2f &vCanvasPos, const Vector2f &vCanvasSize)
	{
		ImDrawList *pDraw = ImGui::GetWindowDrawList();
		constexpr float kGridRadius = 10.0;
		const ImU32 color = IM_COL32(70, 75, 82, 180);

		for (int i = -10; i <= 10; i++)
		{
			Vector2f screenA = Vector2f::Zero();
			Vector2f screenB = Vector2f::Zero();
			float dA = 0;
			float dB = 0;
			if (projectPoint(Vector3f(i, -kGridRadius, 0), vCanvasPos, vCanvasSize,
			                 &screenA, &dA) &&
			    projectPoint(Vector3f(i, kGridRadius, 0), vCanvasPos, vCanvasSize,
			                 &screenB, &dB))
			{
				pDraw->AddLine(ImVec2(screenA.x(), screenA.y()), ImVec2(screenB.x(), screenB.y()),
				               color, 1.0);
			}

			if (projectPoint(Vector3f(-kGridRadius, i, 0), vCanvasPos, vCanvasSize,
			                 &screenA, &dA) &&
			    projectPoint(Vector3f(kGridRadius, i, 0), vCanvasPos, vCanvasSize,
			                 &screenB, &dB))
			{
				pDraw->AddLine(ImVec2(screenA.x(), screenA.y()), ImVec2(screenB.x(), screenB.y()),
				               color, 1.0);
			}
		}
	}

	void w_ImGuiSelectableOctGrid::updateCameraControl(const Vector2f &vCanvasSize)
	{
		if (!ImGui::IsItemHovered())
		{
			return;
		}

		ImGuiIO &io = ImGui::GetIO();
		if (ImGui::IsMouseDragging(ImGuiMouseButton_Left))
		{
			orbit(io.MouseDelta.x * m_sOrbit, io.MouseDelta.y * m_sOrbit);
		}
		if (ImGui::IsMouseDragging(ImGuiMouseButton_Right) ||
		    ImGui::IsMouseDragging(ImGuiMouseButton_Middle))
		{
			pan(io.MouseDelta.x, io.MouseDelta.y, vCanvasSize);
		}
		if (std::fabs(io.MouseWheel) > 1e-6)
		{
			zoom(io.MouseWheel);
		}
	}

	void w_ImGuiSelectableOctGrid::drawSceneCPU(const Vector2f &vCanvasPos,
	                                            const Vector2f &vCanvasSize)
	{
		struct ProjectedLine
		{
			static void draw(w_ImGuiSelectableOctGrid &viewer, const Vector2f &vCanvasPos,
			                 const Vector2f &vCanvasSize, ImDrawList *pDraw,
			                 const IMGUI_VIEWER_OBJ &geometry, const Vector3f &vA,
			                 const Vector3f &vB,
			                 ImU32 color)
			{
				Vector2f screenA = Vector2f::Zero();
				Vector2f screenB = Vector2f::Zero();
				float dA = 0;
				float dB = 0;
				if (!viewer.projectPoint(vA, vCanvasPos, vCanvasSize, &screenA, &dA))
				{
					return;
				}
				if (!viewer.projectPoint(vB, vCanvasPos, vCanvasSize, &screenB, &dB))
				{
					return;
				}

				pDraw->AddLine(ImVec2(screenA.x(), screenA.y()), ImVec2(screenB.x(), screenB.y()),
				               color,
				               std::max(1.0f, geometry.m_matLineWidth * viewer.m_lineScale));
			}
		};

		ImDrawList *pDraw = ImGui::GetWindowDrawList();

		snapshotLock();
		for (const IMGUI_VIEWER_OBJ &geometry : m_vDrawGO)
		{
			auto drawLine = [this, &vCanvasPos, &vCanvasSize, &pDraw, &geometry]
			    (const Vector3f &vA, const Vector3f &vB, ImU32 color)
			{
				ProjectedLine::draw(*this, vCanvasPos, vCanvasSize, pDraw, geometry, vA, vB, color);
			};
			for (const auto &line : geometry.lines())
			{
				drawLine(line.m_vA, line.m_vB, colU32(line.m_vC));
			}
			for (const auto &box : geometry.m_vBox)
			{
				box.forEachEdge(
				    [&drawLine, &box, &geometry](const Vector3f &from, const Vector3f &to)
				    {
					    drawLine(from, to, colU32(box.m_vC, geometry.m_matCol.w()));
				    });
			}

			for (const IMGUI_VIEWER_POINT &point : geometry.points())
			{
				Vector2f vS = Vector2f::Zero();
				float d = 0;
				if (!projectPoint(point.m_vP, vCanvasPos, vCanvasSize, &vS, &d))
				{
					continue;
				}

				const float r = std::max(1.0f, geometry.m_matPointSize * m_pointScale);
				pDraw->AddCircleFilled(ImVec2(vS.x(), vS.y()), r, colU32(point.m_vC), 8);
			}
		}
		snapshotUnlock();
	}

	void w_ImGuiSelectableOctGrid::drawSceneGL(const Vector2f &vCanvasPos,
	                                           const Vector2f &vCanvasSize)
	{
		m_vGLCanvasPos = vCanvasPos;
		m_vGLCanvasSize = vCanvasSize;

		ImDrawList *pDraw = ImGui::GetWindowDrawList();
		pDraw->AddCallback(drawSceneGLCallback, this);
		pDraw->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
	}

#if defined(OKAI_IMGUI_VIEWER_GL)
	void w_ImGuiSelectableOctGrid::renderSceneGL(
	    const Vector2f &vCanvasPos, const Vector2f &vCanvasSize)
	{
		if (!m_pGLRenderer)
		{
			m_pGLRenderer = new ImGuiGLRenderer();
		}
		NULL_(m_pGLRenderer);

		IMGUI_VIEWER_GL_FRAME frame;
		frame.m_vCanvasPos = vCanvasPos;
		frame.m_vCanvasSize = vCanvasSize;
		frame.m_camPose = m_camPose;
		frame.m_camProj = m_camProj;
		frame.m_pointScale = m_pointScale;
		frame.m_lineScale = m_lineScale;
		getCameraBasis(&frame.m_vForward, &frame.m_vRight, &frame.m_vUp);

		snapshotLock();
		bool bSnapshotReady = m_pGLRenderer->prepareSnapshot(
		    m_vDrawGO, m_nDrawPoints, m_nDrawLines, m_snapshotVersion);
		snapshotUnlock();

		if (!bSnapshotReady || !m_pGLRenderer->render(frame))
		{
			m_bGpuRender = false;
		}
	}
#else
	void w_ImGuiSelectableOctGrid::renderSceneGL(const Vector2f &, const Vector2f &)
	{
	}
#endif

	void w_ImGuiSelectableOctGrid::drawSceneGLCallback(const ImDrawList *, const ImDrawCmd *pCmd)
	{
		if (!pCmd || !pCmd->UserCallbackData)
		{
			return;
		}

		w_ImGuiSelectableOctGrid *pViewer =
		    static_cast<w_ImGuiSelectableOctGrid *>(pCmd->UserCallbackData);
		pViewer->renderSceneGL(pViewer->m_vGLCanvasPos, pViewer->m_vGLCanvasSize);
	}

	bool w_ImGuiSelectableOctGrid::collectGeometry(const VIEWER_GEOMETRY_SOURCE &source,
	    GeometryCache &cache, IMGUI_VIEWER_OBJ &object, uint64_t expiry)
	{
		const uint64_t points = source.m_pPCLFramein ? source.m_pPCLFramein->getTstamp() : 0;
		const uint64_t lines = source.m_pLineFramein ? source.m_pLineFramein->getTstamp() : 0;
		if (cache.m_geometry && cache.m_tPoints == points && cache.m_tLines == lines &&
		    expiry <= cache.m_tFirstVisible)
		{
			object.m_geometry = cache.m_geometry;
			return false;
		}

		if (source.m_pPCLFramein && (!cache.m_geometry || cache.m_tPoints != points))
		{
			cache.m_tPoints = source.m_pPCLFramein->get(cache.m_points);
		}
		if (source.m_pLineFramein && (!cache.m_geometry || cache.m_tLines != lines))
		{
			cache.m_tLines = source.m_pLineFramein->get(cache.m_lines);
		}

		auto geometry = std::make_shared<IMGUI_VIEWER_GEOMETRY>();
		uint64_t firstVisible = UINT64_MAX;
		if (source.m_nP > 0)
		{
			geometry->m_vP.reserve(
			    std::min(cache.m_points.size(), static_cast<size_t>(source.m_nP)));
			for (const auto &point : cache.m_points)
			{
				if (geometry->m_vP.size() >= static_cast<size_t>(source.m_nP))
				{
					break;
				}
				if (!point.m_tStamp || point.m_tStamp < expiry || !bFinite(point.m_vP))
				{
					continue;
				}
				geometry->m_vP.push_back({point.m_vP, visibleColor(point.m_vC, source.m_matCol)});
				firstVisible = std::min(firstVisible, point.m_tStamp);
			}
		}
		if (source.m_nL > 0)
		{
			geometry->m_vL.reserve(
			    std::min(cache.m_lines.size(), static_cast<size_t>(source.m_nL)));
			for (const auto &line : cache.m_lines)
			{
				if (geometry->m_vL.size() >= static_cast<size_t>(source.m_nL))
				{
					break;
				}
				if (!line.m_tStamp || line.m_tStamp < expiry || !bFinite(line.m_vPa) ||
				    !bFinite(line.m_vPb))
				{
					continue;
				}
				geometry->m_vL.push_back(
				    {line.m_vPa, line.m_vPb, visibleColor(line.m_vC, source.m_matCol)});
				firstVisible = std::min(firstVisible, line.m_tStamp);
			}
		}
		cache.m_tFirstVisible = firstVisible;
		cache.m_geometry = std::move(geometry);
		object.m_geometry = cache.m_geometry;
		return true;
	}

	void w_ImGuiSelectableOctGrid::collectCells(const VIEWER_GRID_SOURCE &source,
	                                            IMGUI_VIEWER_OBJ *pObj, uint64_t expiry)
	{
		NULL_(pObj);
		NULL_(source.m_pGrid);
		source.m_pGrid->get(&m_cells, expiry, static_cast<size_t>(source.m_nC));
		pObj->m_gridHeader = m_cells.m_header;
		pObj->m_vBox.reserve(m_cells.m_vCell.size());
		for (const auto &cell : m_cells.m_vCell)
		{
			IMGUI_VIEWER_BOX box;
			box.m_id = cell.id();
			std::array<float, 3> center;
			std::array<float, 3> size;
			if (!octgridCellBox(m_cells.m_header, box.m_id, center, size))
			{
				continue;
			}
			box.m_vCenter = Vector3f(center[0], center[1], center[2]);
			box.m_vSize = Vector3f(size[0], size[1], size[2]);
			box.m_vC = Vector4f(cell.m_vC[0] / 255.f, cell.m_vC[1] / 255.f, cell.m_vC[2] / 255.f,
			                    cell.m_vC[3] / 255.f);
			pObj->m_vBox.push_back(box);
		}
	}

	void w_ImGuiSelectableOctGrid::copySnapshot(vector<IMGUI_VIEWER_OBJ> *pVgo)
	{
		NULL_(pVgo);

		snapshotLock();
		*pVgo = m_vDrawGO;
		snapshotUnlock();
	}

	bool w_ImGuiSelectableOctGrid::projectPoint(const Vector3f &vP,
	                                            const Vector2f &vCanvasPos,
	                                            const Vector2f &vCanvasSize,
	                                            Vector2f *pVscreen,
	                                            float *pDepth)
	{
		NULL_F(pVscreen);
		IF_F(vCanvasSize.x() <= 1.0f || vCanvasSize.y() <= 1.0f);

		Vector3f forward = Vector3f::Zero();
		Vector3f right = Vector3f::Zero();
		Vector3f up = Vector3f::Zero();
		getCameraBasis(&forward, &right, &up);

		Vector3f d = {vP.x() - m_camPose.m_vEye.x(), vP.y() - m_camPose.m_vEye.y(),
		              vP.z() - m_camPose.m_vEye.z()};
		const float cameraX = vDot(d, right);
		const float cameraY = vDot(d, up);
		const float cameraZ = vDot(d, forward);

		const float zNear = std::max(0.0001f, m_camProj.m_vNF.x());
		float zFar = m_camProj.m_vNF.y();
		if (zFar <= zNear)
		{
			zFar = FLT_MAX;
		}

		IF_F(cameraZ < zNear);
		IF_F(cameraZ > zFar);

		float nx = 0.0;
		float ny = 0.0;
		if (m_camProj.m_type == 1)
		{
			const float l = m_camProj.m_vLR.x();
			const float rr = m_camProj.m_vLR.y();
			const float b = m_camProj.m_vBT.x();
			const float t = m_camProj.m_vBT.y();
			IF_F(std::fabs(rr - l) <= 1e-6);
			IF_F(std::fabs(t - b) <= 1e-6);

			nx = ((cameraX - l) / (rr - l)) * 2.0f - 1.0f;
			ny = ((cameraY - b) / (t - b)) * 2.0f - 1.0f;
		}
		else
		{
			const float fov = std::clamp(m_camProj.m_fov, 10.0f, 140.0f) * kPI / 180.0;
			const float sy = 1.0 / tan(fov * 0.5);
			const float sx = sy * vCanvasSize.y() / std::max(1.0f, vCanvasSize.x());

			nx = (cameraX * sx) / cameraZ;
			ny = (cameraY * sy) / cameraZ;
		}

		IF_F(!std::isfinite(nx));
		IF_F(!std::isfinite(ny));
		IF_F(nx < -1.5 || nx > 1.5 || ny < -1.5 || ny > 1.5);

		pVscreen->x() = vCanvasPos.x() + (nx * 0.5 + 0.5) * vCanvasSize.x();
		pVscreen->y() = vCanvasPos.y() + (-ny * 0.5 + 0.5) * vCanvasSize.y();

		if (pDepth)
		{
			*pDepth = cameraZ;
		}

		return true;
	}

	void w_ImGuiSelectableOctGrid::getCameraBasis(
	    Vector3f *pForward, Vector3f *pRight, Vector3f *pUp)
	{
		Vector3f forward = vNorm(m_camPose.m_vLookAt - m_camPose.m_vEye);
		if (forward.norm() <= 1e-6)
		{
			forward = Vector3f(0, 0, -1);
		}

		Vector3f right = vNorm(vCross(forward, m_camPose.m_vUp));
		if (right.norm() <= 1e-6)
		{
			right = Vector3f(1, 0, 0);
		}

		Vector3f up = vNorm(vCross(right, forward));
		if (up.norm() <= 1e-6)
		{
			up = Vector3f(0, 1, 0);
		}

		if (pForward)
		{
			*pForward = forward;
		}
		if (pRight)
		{
			*pRight = right;
		}
		if (pUp)
		{
			*pUp = up;
		}
	}

	void w_ImGuiSelectableOctGrid::orbit(float dYaw, float dPitch)
	{
		Vector3f v = m_camPose.m_vEye - m_camPose.m_vLookAt;
		const float r = std::max(0.01f, v.norm());
		const float yaw = std::atan2(v.y(), v.x()) - dYaw;
		float pitch = std::asin(std::clamp(v.z() / r, -0.99f, 0.99f)) + dPitch;
		pitch = std::clamp(pitch, -1.45f, 1.45f);

		const float cp = std::cos(pitch);
		m_camPose.m_vEye.x() = m_camPose.m_vLookAt.x() + r * cp * std::cos(yaw);
		m_camPose.m_vEye.y() = m_camPose.m_vLookAt.y() + r * cp * std::sin(yaw);
		m_camPose.m_vEye.z() = m_camPose.m_vLookAt.z() + r * std::sin(pitch);
		updateCamPose();
	}

	void w_ImGuiSelectableOctGrid::pan(float dx, float dy, const Vector2f &vCanvasSize)
	{
		Vector3f forward = Vector3f::Zero();
		Vector3f right = Vector3f::Zero();
		Vector3f up = Vector3f::Zero();
		getCameraBasis(&forward, &right, &up);

		const float d = std::max(0.01f, (m_camPose.m_vEye - m_camPose.m_vLookAt).norm());
		const float sx = dx / std::max(1.0f, vCanvasSize.x());
		const float sy = dy / std::max(1.0f, vCanvasSize.y());
		Vector3f move = (right * (-sx * d * m_sMove * 100.0)) + (up * (sy * d * m_sMove * 100.0));
		m_camPose.m_vEye += move;
		m_camPose.m_vLookAt += move;
		updateCamPose();
	}

	void w_ImGuiSelectableOctGrid::zoom(float delta)
	{
		Vector3f v = m_camPose.m_vEye - m_camPose.m_vLookAt;
		float scale = std::max(0.05f, 1.0f - delta * m_sZoom);
		m_camPose.m_vEye = m_camPose.m_vLookAt + (v * scale);
		updateCamPose();
	}

	bool w_ImGuiSelectableOctGrid::camBound(void)
	{
		vector<IMGUI_VIEWER_OBJ> vGO;
		copySnapshot(&vGO);

		bool bFound = false;
		Vector3f vMin(FLT_MAX, FLT_MAX, FLT_MAX);
		Vector3f vMax(-FLT_MAX, -FLT_MAX, -FLT_MAX);

		for (const IMGUI_VIEWER_OBJ &geometry : vGO)
		{
			for (const IMGUI_VIEWER_POINT &p : geometry.points())
			{
				expandBounds(vMin, vMax, bFound, p.m_vP);
			}

			for (const IMGUI_VIEWER_LINE &l : geometry.lines())
			{
				expandBounds(vMin, vMax, bFound, l.m_vA);
				expandBounds(vMin, vMax, bFound, l.m_vB);
			}
			for (const auto &box : geometry.m_vBox)
			{
				Vector3f center = box.m_vCenter;
				Vector3f half = box.m_vSize;
				half *= 0.5f;
				expandBounds(vMin, vMax, bFound, center - half);
				expandBounds(vMin, vMax, bFound, center + half);
			}
		}

		IF_F(!bFound);

		Vector3f c = (vMin + vMax) * 0.5;
		const float radius = std::max((vMax - vMin).norm() * 0.5f, 1.0f);
		Vector3f forward = Vector3f::Zero();
		Vector3f right = Vector3f::Zero();
		Vector3f up = Vector3f::Zero();
		getCameraBasis(&forward, &right, &up);
		m_camPose.m_vLookAt = c + m_vCoR;
		m_camPose.m_vEye = m_camPose.m_vLookAt - (forward * (radius * 2.5));
		updateCamPose();

		return true;
	}

	void w_ImGuiSelectableOctGrid::snapshotLock(void)
	{
		pthread_mutex_lock(&m_snapshotMutex);
	}

	void w_ImGuiSelectableOctGrid::snapshotUnlock(void)
	{
		pthread_mutex_unlock(&m_snapshotMutex);
	}
}
