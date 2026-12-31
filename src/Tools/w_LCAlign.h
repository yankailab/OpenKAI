// w_LCAlign.h
// Created on: Mar 6, 2026
// Author: yankai

#ifndef OPENKAI_TOOLS_W_LC_ALIGN_H
#define OPENKAI_TOOLS_W_LC_ALIGN_H

#include "../Universe/w_TransformRigid.h"
#include "../DataObject/d_PCLFrame.h"
#include "../Base/cv.h"
#include "../DataObject/d_RGBFrame.h"
#include "../Protocol/w_JSONBase.h"

#include <array>

namespace kai
{

	class w_LCAlign : public w_ModuleBase
	{
	public:
		w_LCAlign();
		virtual ~w_LCAlign() override;

		virtual bool loadConfig(void) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;
		virtual void clear(void);
		virtual void console(void *pConsole) override;
		virtual void jsonCmd(const json &request, void *pJSONBase) override;

		virtual bool saveConfig(bool bExport) override;

		void updateMatrices(void);
		bool lidarToCamera(const Vector2i &vSizeImg, const Vector3f &vPi, Vector2i &vPo);

		Vector2d getCamFocal(void);
		Vector2d getCamCenter(void);
		std::array<double, 5> getCamDistortion(void);
		std::array<double, 9> getCamR(void);
		std::array<double, 3> getCamT(void);

		void setCamFocal(const Vector2d &vF);
		void setCamCenter(const Vector2d &vC);
		void setCamDistortion(const std::array<double, 5> &aD);
		void setCamR(const std::array<double, 9> &aR);
		void getCamT(const std::array<double, 3> &aT);

	private:
		virtual void updateCalib(void);
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_LCAlign *>(pInstance))->update();
			return nullptr;
		}

	protected:
		w_TransformRigid *m_pTf = nullptr;
		d_PCLFrame *m_pPCLout = nullptr;
		d_PCLFrame *m_pPCLin = nullptr;
		d_RGBFrame *m_pRGBin = nullptr;

		// Camera
		// intrinsics
		Vector2i m_vCsize = Vector2i::Zero();
		Vector2d m_vCf = Vector2d::Zero(); // focal
		Vector2d m_vCc = Vector2d::Zero(); // center
		std::array<double, 5> m_aCdist = {0.0, 0.0, 0.0, 0.0, 0.0}; // k1,k2,p1,p2,k3

		// extrinsics, Camera <- LiDAR: pCam = m_aCr * pLidar + m_aCt
		std::array<double, 9> m_aCr = {1, 0, 0,
		                               0, 1, 0,
		                               0, 0, 1};
		std::array<double, 3> m_aCt = {0.0, 0.0, 0.0};

		// prebuilt matrices for pLC
		Mat m_mCam;
		Mat m_mDistCoeffs;
		Mat m_mRot;
		Mat m_mvR;
		Mat m_mvT;
		pthread_mutex_t m_mtxMat;

		// IMU
		// extrinsics, IMU<-LiDAR: pImu = m_aIr * pLidar + m_aIt
		std::array<double, 9>
			m_aIr = {1, 0, 0,
		             0, 1, 0,
		             0, 0, 1};
		std::array<double, 3> m_aIt = {0, 0, 0};
	};

}
#endif
