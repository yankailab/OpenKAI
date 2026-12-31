#ifndef OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_RTCM_H
#define OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_RTCM_H

#include "../../../DataObject/d_MavlinkStream.h"
#include "../../../Navigation/w_RTCMCast.h"

constexpr int kGPSDataFragments = 180;

namespace kai
{

	class w_APMavRTCM : public w_RTCMCast
	{
	public:
		w_APMavRTCM();
		~w_APMavRTCM();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void);
		virtual bool check(void);
		virtual void console(void *pConsole);

	protected:
		virtual bool writeMavlink(RTCM_MSG *pM);
		virtual void writeMsg(void);
		virtual void handleMsg(const RTCM_MSG &msg);

	protected:
		void updateW(void);
		static void *getUpdateW(void *pInstance)
		{
			((w_APMavRTCM *)pInstance)->updateW();
			return NULL;
		}

		void updateR(void);
		static void *getUpdateR(void *pInstance)
		{
			((w_APMavRTCM *)pInstance)->updateR();
			return NULL;
		}

	protected:
		d_MavlinkStream *m_pMavStreamout = nullptr;

		uint8_t m_iSeq = 0;
	};

}
#endif
