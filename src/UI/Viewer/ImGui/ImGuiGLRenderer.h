// ImGuiGLRenderer.h
// Created on: Sep 7, 2026
// Author: Codex

#ifndef OPENKAI_UI_VIEWER_IM_GUI_IM_GUI_GL_RENDERER_H
#define OPENKAI_UI_VIEWER_IM_GUI_IM_GUI_GL_RENDERER_H

#include "w_ImGuiSelectableOctGrid.h"

#include <cstddef>
#include <vector>

namespace kai
{
	struct IMGUI_VIEWER_GL_FRAME
	{
		Vector2f m_vCanvasPos = Vector2f::Zero();
		Vector2f m_vCanvasSize = Vector2f::Zero();
		GVIEWER_CAM_POSE m_camPose;
		GVIEWER_CAM_PROJ m_camProj;
		Vector3f m_vForward = Vector3f::Zero();
		Vector3f m_vRight = Vector3f::Zero();
		Vector3f m_vUp = Vector3f::Zero();
		float m_pointScale = 1.0f;
		float m_lineScale = 1.0f;
	};

	class ImGuiGLRenderer
	{
	public:
		ImGuiGLRenderer();
		~ImGuiGLRenderer();

		bool bReady(void) const;
		bool prepareSnapshot(const vector<IMGUI_VIEWER_OBJ> &vGO,
		                     size_t nP,
		                     size_t nL,
		                     unsigned long long version);

		void release(void);
		bool render(const IMGUI_VIEWER_GL_FRAME &frame);

	private:
		struct VERTEX
		{
			float m_x;
			float m_y;
			float m_z;
			float m_r;
			float m_g;
			float m_b;
		};

		struct CELL_VERTEX
		{
			float m_x;
			float m_y;
			float m_z;
			float m_r;
			float m_g;
			float m_b;
			float m_a;
		};

		struct DRAW_BATCH
		{
			int m_first = 0;
			int m_count = 0;
			float m_renderPx = 1.0f;
		};

		struct DRAW_CMD
		{
			bool m_bLine = false;
			bool m_bCell = false;
			int m_iBatch = 0;
		};

		bool init(void);
		bool uploadPreparedSnapshot(void);
		void bindVertexLayout(bool cells = false);
		bool compileProgram(void);
		bool compileShader(unsigned int type, const char *pSrc, unsigned int *pShader);
		void updateCameraUniforms(const IMGUI_VIEWER_GL_FRAME &frame);

	private:
		bool m_bInitTried = false;
		bool m_bReady = false;
		bool m_bPendingUpload = false;
		unsigned int m_program = 0;
		unsigned int m_vaoP = 0;
		unsigned int m_vboP = 0;
		unsigned int m_vaoL = 0;
		unsigned int m_vboL = 0;
		unsigned int m_vaoC = 0;
		unsigned int m_vboC = 0;
		int m_attrPos = -1;
		int m_attrCol = -1;
		int m_attrAlpha = -1;
		int m_locEye = -1;
		int m_locRight = -1;
		int m_locUp = -1;
		int m_locForward = -1;
		int m_locCanvasSize = -1;
		int m_locProjType = -1;
		int m_locFovRad = -1;
		int m_locNear = -1;
		int m_locFar = -1;
		int m_locOrtho = -1;
		int m_locPointScale = -1;
		int m_locRoundPoints = -1;
		unsigned long long m_uploadedVersion = 0;
		unsigned long long m_pendingVersion = 0;
		int m_nPoints = 0;
		int m_nLines = 0;
		int m_nCellVertices = 0;
		vector<VERTEX> m_vPointUpload;
		vector<VERTEX> m_vLineUpload;
		vector<CELL_VERTEX> m_vCellUpload;
		vector<DRAW_BATCH> m_vPointBatch;
		vector<DRAW_BATCH> m_vLineBatch;
		vector<DRAW_BATCH> m_vCellBatch;
		vector<DRAW_CMD> m_vDrawCmd;
	};
}

#endif
