// w_RGBDBase.h
// Created on: Jan 2, 2024
// Author: yankai

#ifndef OPENKAI_VISION_RGBD_W_RGBD_BASE_H
#define OPENKAI_VISION_RGBD_W_RGBD_BASE_H

#include "../../DataObject/d_RGBDFrame.h"
#include "../../DataObject/d_PCLFrame.h"
#include "../../DataObject/d_IMUStream.h"
#include "../../Universe/w_TransformRigid.h"

#include "../w_RGBBase.h"

#include <cfloat>
#include <vector>

namespace kai
{
	class w_RGBDBase : public w_RGBBase
	{
	public:
		w_RGBDBase();
		virtual ~w_RGBDBase() override;

		virtual bool loadConfig(void) override;
		virtual bool saveConfig(bool bExport) override;

		virtual bool link(InstanceMgr *pM) override;
		virtual bool check(void) override;
		virtual void console(void *pConsole) override;

		virtual Vector2f getDepthRange(void);
		virtual float getDepthScale(void);
		virtual float getDepthOffset(void);

	protected:
		void transformPCL(vector<GEOMETRY_POINT> &points);

		w_TransformRigid *m_pTf = nullptr;

		// Output frames own their pixels; depth channels are calibrated CV_32FC1.
		d_RGBDFrame *m_pRGBDout = nullptr;
		d_RGBDFrame *m_pRGBDToRGBout = nullptr; // RGBD transformed to RGB
		d_RGBDFrame *m_pRGBDToDepthout = nullptr; // RGBD transformed to D

		d_RGBFrame *m_pDout = nullptr; // real distance unit float mat
		d_RGBFrame *m_pIRout = nullptr;

		d_PCLFrame *m_pPCLout = nullptr;
		d_IMUStream *m_pIMUout = nullptr;

		// post processing thread
		w_Thread *m_pTpp = nullptr;

		// config
		int m_devFPSD = 30;
		Vector2i m_vSizeD = Vector2i(1280, 720);
		Vector2f m_vRangeD = Vector2f(0, FLT_MAX);
		float m_dScale = 1.0; // scaling calibration
		float m_dOfs = 0.0; // offset calibration

		// switches
		bool m_bDepth = true;
		bool m_btDepth = false;
		bool m_btRGB = false;
		bool m_bIR = false;
		bool m_bConfidence = true;
		float m_fConfidenceThr = 0.0;

		bool m_bIMU = false;
		bool m_bPCL = false; // Depth point cloud
		bool m_bPCLRGB = false; // RGB point cloud
	};

}
#endif
