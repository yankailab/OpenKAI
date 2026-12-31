#include "w_APMavBase.h"

namespace kai
{

	w_APMavBase::w_APMavBase()
	{
		m_ieSendHB.init(kNsPerSec);
		m_ieSendMsgInt.init(kNsPerSec);
	}

	w_APMavBase::~w_APMavBase()
	{
	}

	bool w_APMavBase::loadConfig(void)
	{
		IF_F(!this->w_AutopilotBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "myType", m_myType);
		jKv(config, "mySysID", m_mySysID);
		jKv(config, "myComID", m_myComID);
		jKv(config, "targetSysID", m_targetSysID);
		jKv(config, "targetComID", m_targetComID);

		double intervalSec;
		if (jKv(config, "ieSendHB", intervalSec))
		{
			m_ieSendHB.init(intervalSec * kNsPerSec);
		}

		if (jKv(config, "ieSendMsgInt", intervalSec))
		{
			m_ieSendMsgInt.init(intervalSec * kNsPerSec);
		}

		return true;
	}

	bool w_APMavBase::saveConfig(bool bExport)
	{
		IF_F(!w_AutopilotBase::saveConfig(false));

		json &config = *m_pJ;
		config["myType"] = m_myType;
		config["mySysID"] = m_mySysID;
		config["myComID"] = m_myComID;
		config["targetSysID"] = m_targetSysID;
		config["targetComID"] = m_targetComID;
		config["ieSendHB"] = static_cast<double>(m_ieSendHB.m_tInterval) / kNsPerSec;
		config["ieSendMsgInt"] = static_cast<double>(m_ieSendMsgInt.m_tInterval) / kNsPerSec;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_APMavBase::link(InstanceMgr *pM)
	{
		IF_F(!this->w_AutopilotBase::link(pM));
		const json &config = *m_pJ;

		string streamName = "";
		jKv(config, "d_MavlinkStreamIn", streamName);
		m_pMavStreamin = dynamic_cast<d_MavlinkStream *>(
		    static_cast<d_DataObjBase *>(pM->findDataObject(streamName)));
		NULL_F(m_pMavStreamin);

		const json *pJm = jK(config, "mavMsgInt");
		OPENKAI_RETURN_IF(!pJm || !pJm->is_object(), true);
		const json &jm = *pJm;

		for (auto it = jm.begin(); it != jm.end(); it++)
		{
			const json &jEntry = it.value();
			IF_CONT(!jEntry.is_object());

			int id = 0;
			jKv(jEntry, "id", id);
			float tInt = 1;
			jKv(jEntry, "tInt", tInt);

			if (!m_pMavStreamin->setMsgInterval(id, tInt * kNsPerSec))
			{
				LOG_E("Interval msg id = " + i2str(id) + " not found");
			}
		}

		return true;
	}

	bool w_APMavBase::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_APMavBase::check(void)
	{
		NULL_F(m_pMavStreamin);

		return this->w_AutopilotBase::check();
	}

	void w_APMavBase::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_AutopilotBase::console(pConsole);
		NULL_(m_pMavStreamin);

		w_Console *pC = static_cast<w_Console *>(pConsole);
		const auto &position = m_pMavStreamin->get<MavLocalPositionNED>()->get();
		const auto &heartbeat = m_pMavStreamin->get<MavHeartbeat>()->get();
		const auto &imu = m_pMavStreamin->get<MavRawIMU>()->get();

		pC->addMsg("-Local Pos-", 1);
		pC->addMsg("\tx=\t" + f2str(position.x) +
		               "\ty=\t" + f2str(position.y) +
		               "\tz=\t" + f2str(position.z),
		           1);

		pC->addMsg("-System-", 1);
		pC->addMsg("\tstatus=\t" + i2str(heartbeat.system_status));

		pC->addMsg("-Sensor-", 1);
		pC->addMsg("\txAcc=\t" + i2str(static_cast<int32_t>(imu.xacc)) + "\tyAcc=\t" +
		               i2str(static_cast<int32_t>(imu.yacc)) + "\tzAcc=\t" +
		               i2str(static_cast<int32_t>(imu.zacc)),
		           1);
		pC->addMsg("\txGyro=\t" + i2str(static_cast<int32_t>(imu.xgyro)) + "\tyGyro=\t" +
		               i2str(static_cast<int32_t>(imu.ygyro)) + "\tzGyro=\t" +
		               i2str(static_cast<int32_t>(imu.zgyro)),
		           1);
		pC->addMsg("\txMag=\t" + i2str(static_cast<int32_t>(imu.xmag)) + "\tyMag=\t" +
		               i2str(static_cast<int32_t>(imu.ymag)) + "\tzMag=\t" +
		               i2str(static_cast<int32_t>(imu.zmag)),
		           1);
	}

	void w_APMavBase::jsonCmd(const json &request, void *pJSONBase)
	{
		w_JSONBase *pJb = static_cast<w_JSONBase *>(pJSONBase);
		string cmd;
		IF_(!jKv(request, "cmd", cmd));

		if (cmd == "setArm")
		{
			bool bArm = false;
			jKv(request, "bArm", bArm);

			NULL_(pJb);
			json jr = json::object();
			jr["cmd"] = "setArm";
			jr["bSuccess"] = true;
			pJb->sendJson(jr);
		}
	}

	AP_MODE w_APMavBase::getMode(void)
	{
		return m_modeFC;
	}

	AP_ARM w_APMavBase::getArm(void)
	{
		return m_armFC;
	}

	void w_APMavBase::setCustomMode(int32_t mode)
	{
		m_customMode = mode;
	}

	int32_t w_APMavBase::getCustomMode(void)
	{
		return m_customModeFC;
	}

	d_MavlinkStream *w_APMavBase::getMavlinkStream(void)
	{
		return m_pMavStreamin;
	}

	int w_APMavBase::getMyType(void)
	{
		return m_myType;
	}

	uint8_t w_APMavBase::getMySysID(void)
	{
		return m_mySysID;
	}

	uint8_t w_APMavBase::getMyComID(void)
	{
		return m_myComID;
	}

	uint8_t w_APMavBase::getTargetSysID(void)
	{
		return m_targetSysID;
	}

	uint8_t w_APMavBase::getTargetComID(void)
	{
		return m_targetComID;
	}

	void w_APMavBase::setMount(AP_MOUNT &mount)
	{
		IF_(!check());

		m_pMavStreamin->add<MavMountControl>(mount.m_control);
		m_pMavStreamin->add<MavMountConfigure>(mount.m_config);

		mavlink_param_set_t message{};
		message.param_type = MAV_PARAM_TYPE_INT8;
		string id;

		message.param_value = mount.m_config.stab_pitch;
		id = "MNT_STAB_TILT";
		strcpy(message.param_id, id.c_str());
		m_pMavStreamin->add<MavParamSet>(message);

		message.param_value = mount.m_config.stab_roll;
		id = "MNT_STAB_ROLL";
		strcpy(message.param_id, id.c_str());
		m_pMavStreamin->add<MavParamSet>(message);
	}

	int w_APMavBase::getGPSFixType(void)
	{
		return m_gpsFixType;
	}

	int w_APMavBase::getGPSHAcc(void)
	{
		return m_gpsHacc;
	}

	void w_APMavBase::updateApMavSend(void)
	{
		IF_(!check());

		if (m_armFC != m_arm)
		{
			m_pMavStreamin->clComponentArmDisarm(m_arm == apArm_arm);
		}

		if (m_customModeFC != m_customMode)
		{
			mavlink_set_mode_t message{};
			message.base_mode = MAV_MODE_FLAG_CUSTOM_MODE_ENABLED;
			message.custom_mode = m_customMode;
			m_pMavStreamin->add<MavSetMode>(message);
		}

		const uint64_t tNow = getTns();

		// Send Heartbeat
		if (m_ieSendHB.update(tNow))
		{
			mavlink_heartbeat_t heartbeat{};
			heartbeat.type = m_myType;
			heartbeat.autopilot = MAV_AUTOPILOT_INVALID;
			heartbeat.system_status = MAV_STATE_ACTIVE;
			m_pMavStreamin->add<MavHeartbeat>(heartbeat);
		}

		if (m_ieSendMsgInt.update(tNow))
		{
			m_pMavStreamin->sendSetMsgInterval();
		}
	}

	void w_APMavBase::updateApMavRecv(void)
	{
		IF_(!check());

		if (auto *pM = m_pMavStreamin->get<MavHeartbeat>(); pM && pM->bValid())
		{
			const auto &msg = pM->get();
			m_customModeFC = msg.custom_mode;
			// update m_modeFC in inherit class according to vehicle type

			m_armFC = (msg.base_mode & 0b10000000) ? apArm_arm : apArm_disarm;
		}

		if (auto *pM = m_pMavStreamin->get<MavAttitude>(); pM && pM->bValid())
		{
			const auto &msg = pM->get();
			if (m_pTf)
			{
				m_pTf->setAngles(msg.roll, msg.pitch, msg.yaw);
			}
		}

		if (auto *pM = m_pMavStreamin->get<MavGlobalPositionINT>(); pM && pM->bValid())
		{
			const auto &msg = pM->get();
			m_vPosGlobal = Vector4d(msg.lat * 1e-7, msg.lon * 1e-7, msg.alt * 1e-3, msg.hdg * 1e-1);
			m_rAlt = (static_cast<float>(msg.relative_alt)) * 1e-3;
		}

		if (auto *pM = m_pMavStreamin->get<MavLocalPositionNED>(); pM && pM->bValid())
		{
			const auto &msg = pM->get();
			m_vVelocity.x() = msg.vx;
			m_vVelocity.y() = msg.vy;
			m_vVelocity.z() = msg.vz;

			// m_vLocalPos.x() = msg.x;
			// m_vLocalPos.y() = msg.y;
			// m_vLocalPos.z() = msg.z;
		}

		if (auto *pM = m_pMavStreamin->get<MavHomePosition>(); pM && pM->bValid())
		{
			const auto &msg = pM->get();
			m_vPosHome.x() = (static_cast<double>(msg.latitude)) * 1e-7;
			m_vPosHome.y() = (static_cast<double>(msg.longitude)) * 1e-7;
			m_vPosHome.z() = (static_cast<double>(msg.altitude)) * 1e-3;
		}
		else
		{
			// m_pMavStreamin->clGetHomePosition();
		}

		// Battery status
		if (auto *pM = m_pMavStreamin->get<MavBatteryStatus>(); pM && pM->bValid())
		{
			const auto &msg = pM->get();
			m_battery = static_cast<float>(msg.battery_remaining) * 0.01;
		}

		// GPS raw
		if (auto *pM = m_pMavStreamin->get<MavGpsRawINT>(); pM && pM->bValid())
		{
			const auto &msg = pM->get();
			m_gpsFixType = static_cast<int>(msg.fix_type);
			m_gpsHacc = msg.h_acc;
		}
	}

	void w_APMavBase::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			updateApMavRecv();

			updateApMavSend();
		}
	}

}
