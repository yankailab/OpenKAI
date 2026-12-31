#include "w_APMavMove.h"

namespace kai
{

	w_APMavMove::w_APMavMove()
	{
	}

	w_APMavMove::~w_APMavMove()
	{
	}

	bool w_APMavMove::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());

		m_pRCChan[0] = nullptr;
		m_pRCChan[1] = &m_rcOverride.chan1_raw;
		m_pRCChan[2] = &m_rcOverride.chan2_raw;
		m_pRCChan[3] = &m_rcOverride.chan3_raw;
		m_pRCChan[4] = &m_rcOverride.chan4_raw;
		m_pRCChan[5] = &m_rcOverride.chan5_raw;
		m_pRCChan[6] = &m_rcOverride.chan6_raw;
		m_pRCChan[7] = &m_rcOverride.chan7_raw;
		m_pRCChan[8] = &m_rcOverride.chan8_raw;
		m_pRCChan[9] = &m_rcOverride.chan9_raw;
		m_pRCChan[10] = &m_rcOverride.chan10_raw;
		m_pRCChan[11] = &m_rcOverride.chan11_raw;
		m_pRCChan[12] = &m_rcOverride.chan12_raw;
		m_pRCChan[13] = &m_rcOverride.chan13_raw;
		m_pRCChan[14] = &m_rcOverride.chan14_raw;
		m_pRCChan[15] = &m_rcOverride.chan15_raw;
		m_pRCChan[16] = &m_rcOverride.chan16_raw;
		m_pRCChan[17] = &m_rcOverride.chan17_raw;
		m_pRCChan[18] = &m_rcOverride.chan18_raw;

		for (int i = 1; i < kAPMavRCChannels; i++)
		{
			*m_pRCChan[i] = UINT16_MAX;
		}

		return true;
	}

	bool w_APMavMove::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_APMavMove::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));
		const json &config = *m_pJ;

		string instanceName = "";
		jKv(config, "w_APMavBase", instanceName);
		m_pAP = static_cast<w_APMavBase *>(pM->findModule(instanceName));
		IF_Le_F(!m_pAP, "w_APMavBase not found: " + instanceName);

		return true;
	}

	bool w_APMavMove::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_APMavMove::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();
		}
	}

	void w_APMavMove::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ModuleBase::console(pConsole);

		w_Console *pC = static_cast<w_Console *>(pConsole);

		string strRC = "RC chan: ";
		for (uint16_t *pC : m_pRCChan)
		{
			int rc = 0;
			if (pC)
			{
				rc = *pC;
			}

			strRC += i2str(rc) + " | ";
		}

		pC->addMsg(strRC);
	}

	bool w_APMavMove::check(void)
	{
		NULL_F(m_pAP);
		IF_F(!m_pAP->getMavlinkStream());

		return this->w_ModuleBase::check();
	}

	void w_APMavMove::setHold(void)
	{
		IF_(!check());

		mavlink_set_position_target_local_ned_t spt{};
		spt.coordinate_frame = MAV_FRAME_BODY_OFFSET_NED;
		spt.x = 0.0;
		spt.y = 0.0;
		spt.z = 0.0;
		spt.vx = 0;
		spt.vy = 0;
		spt.vz = 0;
		spt.yaw = 0.0;
		spt.yaw_rate = 0.0;
		spt.type_mask = 0b0000010111000111;
		m_pAP->getMavlinkStream()->add<MavSetPositionTargetLocalNED>(
		    spt, m_pAP->getMySysID(), m_pAP->getMyComID());
	}

	void w_APMavMove::setHdg(float yawAngle, float yawRate, bool bYaw, bool bYawRate, uint8_t frame)
	{
		IF_(!check());

		mavlink_set_position_target_local_ned_t spt{};
		spt.coordinate_frame = frame;
		spt.x = 0.0;
		spt.y = 0.0;
		spt.z = 0.0;
		spt.vx = 0;
		spt.vy = 0;
		spt.vz = 0;
		spt.yaw = yawAngle;
		spt.yaw_rate = yawRate;
		spt.type_mask = 0b0000000111000111; // AVP
		if (!bYaw)
		{
			spt.type_mask |= kIgnoreYaw;
		}
		if (!bYawRate)
		{
			spt.type_mask |= kIgnoreYawRate;
		}

		m_pAP->getMavlinkStream()->add<MavSetPositionTargetLocalNED>(
		    spt, m_pAP->getMySysID(), m_pAP->getMyComID());
	}

	void w_APMavMove::setVlocal(const Vector4f &vSpd, bool bYaw, bool bYawRate, uint8_t frame)
	{
		IF_(!check());

		mavlink_set_position_target_local_ned_t spt{};
		spt.coordinate_frame = frame;
		spt.vx = vSpd.x(); // forward
		spt.vy = vSpd.y(); // right
		spt.vz = vSpd.z(); // down
		spt.yaw = 0.0;
		spt.yaw_rate = vSpd.w();
		spt.type_mask = 0b0000000111000111; // AVP
		if (!bYaw)
		{
			spt.type_mask |= kIgnoreYaw;
		}
		if (!bYawRate)
		{
			spt.type_mask |= kIgnoreYawRate;
		}

		m_pAP->getMavlinkStream()->add<MavSetPositionTargetLocalNED>(
		    spt, m_pAP->getMySysID(), m_pAP->getMyComID());
	}

	void w_APMavMove::setPlocal(const Vector4f &vP, bool bYaw, bool bYawRate, uint8_t frame)
	{
		IF_(!check());

		mavlink_set_position_target_local_ned_t spt{};
		spt.coordinate_frame = frame;
		spt.x = vP.x(); // forward
		spt.y = vP.y(); // right
		spt.z = vP.z(); // down
		spt.yaw = 0.0;
		spt.yaw_rate = vP.w();
		spt.type_mask = 0b0000000111111000; // AVP
		if (!bYaw)
		{
			spt.type_mask |= kIgnoreYaw;
		}
		if (!bYawRate)
		{
			spt.type_mask |= kIgnoreYawRate;
		}

		m_pAP->getMavlinkStream()->add<MavSetPositionTargetLocalNED>(
		    spt, m_pAP->getMySysID(), m_pAP->getMyComID());
	}

	void w_APMavMove::setPglobal(const Vector4d &vP, bool bYaw, bool bYawRate, uint8_t frame)
	{
		IF_(!check());

		mavlink_set_position_target_global_int_t spt{};
		spt.coordinate_frame = frame;
		spt.lat_int = vP.x() * 1e7;
		spt.lon_int = vP.y() * 1e7;
		spt.alt = vP.z();
		spt.vx = 0.0;
		spt.vy = 0.0;
		spt.vz = 0.0;
		spt.yaw = vP.w();
		spt.type_mask = 0b0000000111111000; // AVP
		if (!bYaw)
		{
			spt.type_mask |= kIgnoreYaw;
		}
		if (!bYawRate)
		{
			spt.type_mask |= kIgnoreYawRate;
		}

		m_pAP->getMavlinkStream()->add<MavSetPositionTargetGlobalINT>(
		    spt, m_pAP->getMySysID(), m_pAP->getMyComID());
	}

	void w_APMavMove::doReposition(const Vector4d &vP,
	                               float speed,
	                               float radius,
	                               uint8_t frame)
	{
		IF_(!check());

		mavlink_command_int_t message{};
		message.frame = frame;
		message.command = MAV_CMD_DO_REPOSITION;
		message.param1 = speed;
		message.param2 = 0;
		message.param3 = radius;
		message.param4 = vP.w();
		message.x = static_cast<int32_t>(vP.x() * 1e7);
		message.y = static_cast<int32_t>(vP.y() * 1e7);
		message.z = vP.z();

		m_pAP->getMavlinkStream()->add<MavCommandInt>(
		    message, m_pAP->getMySysID(), m_pAP->getMyComID());
	}

	void w_APMavMove::setYawSpeed(float steer, float speed, float yawMode)
	{
		IF_(!check());

		m_pAP->getMavlinkStream()->clNavSetYawSpeed(steer,
			speed, yawMode, m_pAP->getMySysID(), m_pAP->getMyComID());
	}

	void w_APMavMove::setRCChan(uint8_t iChan, uint16_t value, bool bSendCmd)
	{
		IF_(iChan < 1);
		IF_(iChan >= kAPMavRCChannels);
		NULL_(m_pRCChan[iChan]);

		*m_pRCChan[iChan] = value;

		IF_(!bSendCmd);
		NULL_(m_pAP);
		m_pAP->getMavlinkStream()->add<MavRcChannelsOverride>(
		    m_rcOverride, m_pAP->getMySysID(), m_pAP->getMyComID());
	}

	void w_APMavMove::releaseRCOverride(void)
	{
		for (uint16_t *pC : m_pRCChan)
		{
			IF_CONT(!pC);
			*pC = 0;
		}

		NULL_(m_pAP);
		m_pAP->getMavlinkStream()->add<MavRcChannelsOverride>(
		    m_rcOverride, m_pAP->getMySysID(), m_pAP->getMyComID());
	}

}
