#ifndef OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_VISION_ESTIMATE_H
#define OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_VISION_ESTIMATE_H

#include "../../../Navigation/w_NavBase.h"
#include "w_APMavBase.h"

// https://ardupilot.org/copter/docs/common-vio-tracking-camera.html

namespace kai
{

	class w_APMavVisionEstimate : public w_ModuleBase
	{
	public:
		w_APMavVisionEstimate();
		~w_APMavVisionEstimate() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;
		virtual void update(void) override;
		virtual void console(void *pConsole) override;

	protected:
		void sendPosEstimate(void);
		void sendSpeedEstimate(void);
		void updateResetCounter(void);
		bool bNaN(void);
		bool updateVisionEstimate(void);

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_APMavVisionEstimate *>(pInstance))->update();
			return nullptr;
		}

	protected:
		w_APMavBase *m_pAP = nullptr;
		w_NavBase *m_pNav = nullptr;

		float m_linearAccelCov = 0.01;
		float m_angularVelCov = 0.01;
		float m_conf;
		float m_covPose;
		float m_covTwist;
		Eigen::Matrix4f m_mTsensor2aero;
		Eigen::Matrix4f m_mTaero2sensor;
		float m_thrJumpPos = 0.1; // m
		float m_thrJumpSpd = 20.0; // m/s
		Vector3f m_vTprev = Vector3f::Zero();
		Vector3f m_vVprev = Vector3f::Zero();
		int m_iReset = 0;
		Vector3i m_vAxisRPY = Vector3i::Zero();

		int m_apModeInError = -1;
		bool m_bNaN = false;
		bool m_bPos = true;
		bool m_bSpd = true;
		mavlink_vision_position_estimate_t m_dPos;
		mavlink_vision_speed_estimate_t m_dSpd;
	};

}
#endif
