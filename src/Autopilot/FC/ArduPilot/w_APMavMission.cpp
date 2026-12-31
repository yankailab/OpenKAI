#include "w_APMavMission.h"

namespace kai
{

	w_APMavMission::w_APMavMission()
	{
	}

	w_APMavMission::~w_APMavMission()
	{
		stop();
	}

	bool w_APMavMission::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "tOutSec", m_tOutSec);

		return true;
	}

	bool w_APMavMission::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		config["tOutSec"] = m_tOutSec;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_APMavMission::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));
		const json &config = *m_pJ;

		string instanceName = "";
		jKv(config, "w_APMavBase", instanceName);
		m_pAP = static_cast<w_APMavBase *>(pM->findModule(instanceName));
		NULL_F(m_pAP);

		return true;
	}

	bool w_APMavMission::start(void)
	{
		IF_F(!check());
		NULL_F(m_pT);
		m_pMavStreamin = m_pAP->getMavlinkStream();
		return m_pT->startThread(getUpdate, this);
	}

	void w_APMavMission::stop(void)
	{
		if (m_pT)
		{
			m_pT->join();
		}

		clearMavlinkCallbacks();
	}

	bool w_APMavMission::check(void)
	{
		NULL_F(m_pAP);
		NULL_F(m_pAP->getMavlinkStream());

		return this->w_ModuleBase::check();
	}

	void w_APMavMission::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ModuleBase::console(pConsole);

		w_Console *pC = static_cast<w_Console *>(pConsole);
		pC->addMsg("mState = " + i2str(m_mState), 1);

		pC->addMsg("Upload------", 1);
		pC->addMsg("iMissionUL = " + i2str(m_vMissionUL.size()), 1);

		pC->addMsg("Download----", 1);
		pC->addMsg("mIdxDL = " + i2str(m_mIdxDL), 1);
		pC->addMsg("nMissionDL = " + i2str(m_nMissionDL), 1);
		pC->addMsg("iMissionDL = " + i2str(m_iMissionDL), 1);
	}

	void w_APMavMission::clearMission(void)
	{
		m_vMissionDL.clear();
		m_mIdxDL = -1;
	}

	// Download
	void w_APMavMission::downloadMission(void)
	{
		IF_(m_mState == apMission_DL_missionRequestList);
		IF_(m_mState == apMission_DL_missionCount);
		IF_(m_mState == apMission_DL_missionRequestInt);
		IF_(m_mState == apMission_DL_missionAck);

		m_mState = apMission_DL_missionRequestList;
	}

	// Upload
	void w_APMavMission::uploadMission(void)
	{
		// TODO:
	}

	void w_APMavMission::clearMavlinkCallbacks(void)
	{
		NULL_(m_pMavStreamin);

		m_pMavStreamin->get<MavMissionRequestInt>()->clearCbRecv(sCbMavRecvMissionRequestInt, this);
		m_pMavStreamin->get<MavMissionAck>()->clearCbRecv(sCbMavRecvMissionAck, this);
		m_pMavStreamin->get<MavMissionCount>()->clearCbRecv(sCbMavRecvMissionCount, this);
		m_pMavStreamin->get<MavMissionItemInt>()->clearCbRecv(sCbMavRecvMissionItemInt, this);
	}

	void w_APMavMission::updateMission(void)
	{
		IF_(!check());

		d_MavlinkStream *pMavin = m_pMavStreamin;

		if (m_mState == apMission_none)
		{
			clearMavlinkCallbacks();

			return;
		}

		// Upload
		if (m_mState == apMission_UL_missionCount)
		{
			m_tOut.setTout(m_tOutSec * kNsPerSec);
			m_tOut.reStart(getTns());

			m_mState = apMission_UL_missionRequestInt;
			pMavin->get<MavMissionRequestInt>()->addCbRecv(sCbMavRecvMissionRequestInt, this);
			pMavin->get<MavMissionAck>()->addCbRecv(sCbMavRecvMissionAck, this);

			sendMissionCount();
		}

		if (m_mState == apMission_UL_missionRequestInt)
		{
			m_mState = apMission_UL_missionCount;
		}

		if (m_mState == apMission_UL_missionAck)
		{
			m_mState = apMission_none;
		}

		// Download
		if (m_mState == apMission_DL_missionRequestList)
		{
			m_tOut.setTout(m_tOutSec * kNsPerSec);
			m_tOut.reStart(getTns());

			pMavin->get<MavMissionCount>()->addCbRecv(sCbMavRecvMissionCount, this);
			m_mState = apMission_DL_missionCount;
		}

		if (m_mState == apMission_DL_missionCount)
		{
			sendMissionRequestList();
			checkTimeOut();
		}

		if (m_mState == apMission_DL_missionRequestInt)
		{
			sendMissionRequestInt();
			checkTimeOut();
		}

		if (m_mState == apMission_DL_missionAck)
		{
			sendMissionAck();
			m_mState = apMission_none;
		}
	}

	void w_APMavMission::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			downloadMission();
			updateMission();
		}
	}

	void w_APMavMission::sendMissionCount(void)
	{
		mavlink_mission_count_t payload{};
		payload.count = m_vMissionDL.size();

		m_pAP->getMavlinkStream()->add<MavMissionCount>(payload);
	}

	void w_APMavMission::cbMavRecvMissionRequestInt(void *pMsg)
	{
		IF_(!check());
		NULL_(pMsg);
		IF_(m_mState != apMission_UL_missionRequestInt);

		// MavMissionRequestInt *pM = (MavMissionRequestInt *)pMsg;

		// reply the requested mission item
		mavlink_mission_item_int_t payload{};
		// d.seq = ;
		// d.mission_type = ;
		m_pAP->getMavlinkStream()->add<MavMissionItemInt>(payload);

		// restart timeout
		m_tOut.reStart(getTns());
	}

	void w_APMavMission::cbMavRecvMissionAck(void *pMsg)
	{
		IF_(!check());
		NULL_(pMsg);
		IF_(m_mState != apMission_UL_missionRequestInt);

		// MavMissionAck *pM = (MavMissionAck *)pMsg;

		// restart timeout
		m_tOut.reStart(getTns());

		m_mState = apMission_UL_missionAck;
	}

	void w_APMavMission::sendMissionRequestList(void)
	{
		mavlink_mission_request_list_t payload{};
		// d.mission_type = ;
		m_pAP->getMavlinkStream()->add<MavMissionRequestList>(payload);
	}

	void w_APMavMission::cbMavRecvMissionCount(void *pMsg)
	{
		IF_(!check());
		NULL_(pMsg);
		IF_(m_mState != apMission_DL_missionCount);

		MavMissionCount *pM = static_cast<MavMissionCount *>(pMsg);
		m_nMissionDL = pM->get().count;
		m_iMissionDL = 0;

		m_pMavStreamin->get<MavMissionItemInt>()->addCbRecv(sCbMavRecvMissionItemInt, this);
		m_mState = apMission_DL_missionRequestInt;
		m_tOut.reStart(getTns());
	}

	void w_APMavMission::sendMissionRequestInt(void)
	{
		mavlink_mission_request_int_t payload{};
		payload.mission_type = MAV_MISSION_TYPE_MISSION;
		payload.seq = m_iMissionDL;
		m_pAP->getMavlinkStream()->add<MavMissionRequestInt>(payload);
	}

	void w_APMavMission::cbMavRecvMissionItemInt(void *pMsg)
	{
		IF_(!check());
		NULL_(pMsg);
		IF_(m_mState != apMission_DL_missionRequestInt);

		MavMissionItemInt *pM = static_cast<MavMissionItemInt *>(pMsg);
		IF_(pM->get().seq < m_iMissionDL);

		AP_MISSION mission;
		mission.m_missionType = pM->get().mission_type;
		// TODO:

		m_iMissionDL++;

		m_tOut.reStart(getTns());
		IF_(pM->get().seq < m_nMissionDL - 1);

		m_mState = apMission_DL_missionAck;
	}

	void w_APMavMission::sendMissionAck(void)
	{
		mavlink_mission_ack_t payload{};
		m_pAP->getMavlinkStream()->add<MavMissionAck>(payload);
	}

	void w_APMavMission::checkTimeOut(void)
	{
		if (m_tOut.bTout(getTns()))
		{
			m_mState = apMission_none;
		}
	}

	void w_APMavMission::missionCurrent(void)
	{
		IF_(!check());

		mavlink_mission_current_t payload{};
		m_pAP->getMavlinkStream()->add<MavMissionCurrent>(payload);
	}

	void w_APMavMission::missionSetCurrent(void)
	{
		IF_(!check());

		mavlink_mission_set_current_t payload{};
		m_pAP->getMavlinkStream()->add<MavMissionSetCurrent>(payload);
	}

	void w_APMavMission::statusText(void)
	{
		IF_(!check());

		mavlink_statustext_t payload{};
		m_pAP->getMavlinkStream()->add<MavStatusText>(payload);
	}

	void w_APMavMission::missionClearAll(void)
	{
		IF_(!check());

		mavlink_mission_clear_all_t payload{};
		m_pAP->getMavlinkStream()->add<MavMissionClearAll>(payload);
	}

	void w_APMavMission::missionItemReached(void)
	{
		IF_(!check());

		mavlink_mission_item_reached_t payload{};
		m_pAP->getMavlinkStream()->add<MavMissionItemReached>(payload);
	}

}
