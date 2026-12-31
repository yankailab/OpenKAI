// w_GeometryViewerBase.h
// Created on: May 28, 2020
// Author: yankai

#ifndef OPENKAI_UNIVERSE_GEOMETRY_W_GEOMETRY_VIEWER_BASE_H
#define OPENKAI_UNIVERSE_GEOMETRY_W_GEOMETRY_VIEWER_BASE_H

#include "../../Base/w_ModuleBase.h"

#include <cfloat>
#include <cstdint>

namespace kai
{
	struct GVIEWER_CAM_PROJ
	{
		int m_type = 0; // 0:Perspective, 1:Ortho
		float m_fov = 70.0;

		// rendering boundaries in Ortho mode
		Vector2f m_vLR = {-10, 10};
		Vector2f m_vBT = {-10, 10};
		Vector2f m_vNF = {0, FLT_MAX}; // near & far plane
	};

	struct GVIEWER_CAM_POSE
	{
		Vector3f m_vLookAt = {0, 0, 0};
		Vector3f m_vEye = {0, 0, 1};
		Vector3f m_vUp = {0, 1, 0};
	};

	class w_GeometryViewerBase : public w_ModuleBase
	{
	public:
		w_GeometryViewerBase();
		virtual ~w_GeometryViewerBase() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void) override;
		virtual bool check(void) override;

		virtual void resetCamPose(void);
		virtual void setCamPose(const GVIEWER_CAM_POSE &camPose);
		virtual GVIEWER_CAM_POSE getCamPose(void);
		virtual void setCamProj(const GVIEWER_CAM_PROJ &camProj);
		virtual GVIEWER_CAM_PROJ getCamProj(void);

	private:
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_GeometryViewerBase *>(pInstance))->update();
			return nullptr;
		}

	protected:
		virtual void updateAllGeometries(void);
		virtual void updateCamProj(void);
		virtual void updateCamPose(void);

	protected:
		// rendering
		Vector2i m_vWinSize = Vector2i::Zero();
		bool m_bFullScreen = false;

		GVIEWER_CAM_PROJ m_camProj;
		GVIEWER_CAM_POSE m_camPose;
		GVIEWER_CAM_POSE m_camPoseDefault;
		Vector3f m_vCoR = Vector3f::Zero(); // center of rotation

		// Per-source rendering limits; input storage belongs to DataObjects.
		int m_nPbuf = 200000;
		int m_nLbuf = 100000;
		uint64_t m_dTexpire = 0; // nanoseconds; zero disables expiry
	};

}
#endif
