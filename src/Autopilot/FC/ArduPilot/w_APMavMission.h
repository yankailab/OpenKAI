#ifndef OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_MISSION_H
#define OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_MISSION_H

#include "../../../Protocol/w_JSONBase.h"
#include "../../../Utility/utilEvent.h"
#include "w_APMavMove.h"
#include "../../../Base/macro.h"

#include <cstdint>
#include <vector>

namespace kai
{
	struct AP_MISSION
	{
		void clear(void)
		{
			m_missionID = -1;
			m_vP.setZero();
			m_vPlookAt.setZero();
			m_spd = 0.0;
			m_tDelay = 0;
		}

		int m_missionID;
		uint8_t m_missionType;
		Vector4d m_vP = Vector4d::Zero(); // lat, lng, alt, hdg
		Vector4d m_vPlookAt = Vector4d::Zero();
		float m_spd;
		uint64_t m_tDelay;
	};

	enum AP_MISSION_STATE
	{
		apMission_none = 0,

		apMission_UL_missionCount = 1,
		apMission_UL_missionRequestInt = 2,
		apMission_UL_missionAck = 3,

		apMission_DL_missionRequestList = 4,
		apMission_DL_missionCount = 5,
		apMission_DL_missionRequestInt = 6,
		apMission_DL_missionAck = 7,
	};

	class w_APMavMission : public w_ModuleBase
	{
	public:
		w_APMavMission();
		~w_APMavMission() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		void stop(void) override;
		virtual bool check(void) override;
		virtual void console(void *pConsole) override;

		void clearMission(void);
		void downloadMission(void);
		void uploadMission(void);

		// Upload
		static void sCbMavRecvMissionRequestInt(void *pMsg, void *pInst)
		{
			NULL_(pInst);
			(static_cast<w_APMavMission *>(pInst))->cbMavRecvMissionRequestInt(pMsg);
		}

		static void sCbMavRecvMissionAck(void *pMsg, void *pInst)
		{
			NULL_(pInst);
			(static_cast<w_APMavMission *>(pInst))->cbMavRecvMissionAck(pMsg);
		}

		// Download
		static void sCbMavRecvMissionCount(void *pMsg, void *pInst)
		{
			NULL_(pInst);
			(static_cast<w_APMavMission *>(pInst))->cbMavRecvMissionCount(pMsg);
		}

		static void sCbMavRecvMissionItemInt(void *pMsg, void *pInst)
		{
			NULL_(pInst);
			(static_cast<w_APMavMission *>(pInst))->cbMavRecvMissionItemInt(pMsg);
		}

	private:
		void clearMavlinkCallbacks(void);
		void updateMission(void);
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_APMavMission *>(pInstance))->update();
			return nullptr;
		}

	protected:
		// upload
		void sendMissionCount(void);
		void cbMavRecvMissionRequestInt(void *pMsg);
		void cbMavRecvMissionAck(void *pMsg);

		// download
		void sendMissionRequestList(void);
		void cbMavRecvMissionCount(void *pMsg);
		void sendMissionRequestInt(void);
		void cbMavRecvMissionItemInt(void *pMsg);
		void sendMissionAck(void);

		void checkTimeOut(void);
		void missionCurrent(void);
		void missionSetCurrent(void);
		void statusText(void);
		void missionClearAll(void);
		void missionItemReached(void);

	protected:
		w_APMavBase *m_pAP = nullptr;
		d_MavlinkStream *m_pMavStreamin = nullptr;

		vector<AP_MISSION> m_vMissionUL;
		int m_iMissionUL;
		uint64_t m_tUpdatedUL;

		vector<AP_MISSION> m_vMissionDL;
		int m_nMissionDL;
		int m_iMissionDL;
		int m_mIdxDL = -1; // current mission index
		uint64_t m_tUpdatedDL;

		AP_MISSION_STATE m_mState = apMission_none;
		TIME_OUT m_tOut;
		int m_tOutSec = 10;
	};

}
#endif
