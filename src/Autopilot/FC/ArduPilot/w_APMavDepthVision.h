
#ifndef OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_DEPTH_VISION_H
#define OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_DEPTH_VISION_H

#include "../../../Vision/RGBD/w_RGBDBase.h"
#include "w_APMavBase.h"

#include <cstdint>
#include <string>

constexpr int kDepthROIs = 16;

namespace kai
{

	struct DEPTH_ROI
	{
		string m_configKey;
		uint8_t m_orientation;
		Vector4f m_roi = Vector4f::Zero();
		float m_minD;

		void init(void)
		{
			m_minD = 0.0;
			m_orientation = 0;
			m_roi.setZero();
		}
	};

	class w_APMavDepthVision : public w_ModuleBase
	{
	public:
		w_APMavDepthVision();
		~w_APMavDepthVision() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual void update(void) override;

	protected:
		w_APMavBase *m_pAP = nullptr;
		w_RGBDBase *m_pDV = nullptr;

		int m_nROI = 0;
		DEPTH_ROI m_pROI[kDepthROIs];
	};

}
#endif
