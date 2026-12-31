// d_MavlinkStream.cpp
// Created on: Sep 28, 2026
// Author: yankai

#include "d_MavlinkStream.h"

namespace kai
{

	d_MavlinkStream::d_MavlinkStream()
	{
		m_vpMsgRegistry.push_back(&m_attitude);
		m_vpMsgRegistry.push_back(&m_attitudeQuaternion);
		m_vpMsgRegistry.push_back(&m_batteryStatus);
		m_vpMsgRegistry.push_back(&m_buttonChange);
		m_vpMsgRegistry.push_back(&m_commandAck);
		m_vpMsgRegistry.push_back(&m_cmdInt);
		m_vpMsgRegistry.push_back(&m_cmdLong);
		m_vpMsgRegistry.push_back(&m_distanceSensor);
		m_vpMsgRegistry.push_back(&m_globalPositionINT);
		m_vpMsgRegistry.push_back(&m_globalVisionPositionEstimate);
		m_vpMsgRegistry.push_back(&m_gpsInput);
		m_vpMsgRegistry.push_back(&m_gpsRawINT);
		m_vpMsgRegistry.push_back(&m_gpsRTCMData);
		m_vpMsgRegistry.push_back(&m_heartbeat);
		m_vpMsgRegistry.push_back(&m_highresIMU);
		m_vpMsgRegistry.push_back(&m_homePosition);
		m_vpMsgRegistry.push_back(&m_landingTarget);
		m_vpMsgRegistry.push_back(&m_localPositionNED);

		m_vpMsgRegistry.push_back(&m_missionAck);
		m_vpMsgRegistry.push_back(&m_missionClearAll);
		m_vpMsgRegistry.push_back(&m_missionCount);
		m_vpMsgRegistry.push_back(&m_missionCurrent);
		m_vpMsgRegistry.push_back(&m_missionItemInt);
		m_vpMsgRegistry.push_back(&m_missionItemReached);
		m_vpMsgRegistry.push_back(&m_missionRequestInt);
		m_vpMsgRegistry.push_back(&m_missionRequestList);
		m_vpMsgRegistry.push_back(&m_missionSetCurrent);

		m_vpMsgRegistry.push_back(&m_mountConfigure);
		m_vpMsgRegistry.push_back(&m_mountControl);
		m_vpMsgRegistry.push_back(&m_mountStatus);
		m_vpMsgRegistry.push_back(&m_paramRequestRead);
		m_vpMsgRegistry.push_back(&m_paramSet);
		m_vpMsgRegistry.push_back(&m_paramValue);
		m_vpMsgRegistry.push_back(&m_positionTargetLocalNED);
		m_vpMsgRegistry.push_back(&m_positionTargetGlobalINT);
		m_vpMsgRegistry.push_back(&m_radioStatus);
		m_vpMsgRegistry.push_back(&m_rawIMU);
		m_vpMsgRegistry.push_back(&m_rcChannels);
		m_vpMsgRegistry.push_back(&m_rcChannelsOverride);
		m_vpMsgRegistry.push_back(&m_requestDataStream);
		m_vpMsgRegistry.push_back(&m_servoOutputRaw);
		m_vpMsgRegistry.push_back(&m_setAttitudeTarget);
		m_vpMsgRegistry.push_back(&m_setMode);
		m_vpMsgRegistry.push_back(&m_setPositionTargetLocalNED);
		m_vpMsgRegistry.push_back(&m_setPositionTargetGlobalINT);
		m_vpMsgRegistry.push_back(&m_statusText);
		m_vpMsgRegistry.push_back(&m_sysStatus);
		m_vpMsgRegistry.push_back(&m_scaledIMU);
		m_vpMsgRegistry.push_back(&m_visionPositionEstimate);
		m_vpMsgRegistry.push_back(&m_visionSpeedEstimate);
		clearMsgQueue();
	}

	d_MavlinkStream::~d_MavlinkStream()
	{
	}

	bool d_MavlinkStream::loadConfig(void)
	{
		IF_F(!this->d_DataObjBase::loadConfig());
		json &config = *m_pJ;

		size_t nMsgQueue = m_nMsgQueue;
		jKv(config, "nMsgQueue", nMsgQueue);
		IF_Le_F(nMsgQueue == 0, "Invalid MAVLink message queue capacity");
		clearMsgQueue(nMsgQueue);

		return true;
	}

	bool d_MavlinkStream::saveConfig(bool bExport)
	{
		IF_F(!this->d_DataObjBase::saveConfig(false));
		{
			std::shared_lock lock(m_sMutexMq);
			json &config = *m_pJ;
			config["nMsgQueue"] = m_nMsgQueue;
		}

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	void d_MavlinkStream::console(void *pConsole)
	{
		NULL_(pConsole);
		d_DataObjBase::console(pConsole);
	}

	bool d_MavlinkStream::decode(const mavlink_message_t &msg)
	{
		std::lock_guard<std::recursive_mutex> lock(m_receiveMutex);
		for (MavMsgBase *pM : m_vpMsgRegistry)
		{
			IF_CONT(pM->getID() != msg.msgid);

			// Deliver each segment synchronously; callers assemble fragmented messages.
			pM->decode(msg);

			LOG_I("Decoded MSG_ID: " + i2str(msg.msgid));
			return true;
		}

		LOG_I("Unknown MSG_ID: " + i2str(msg.msgid));
		return false;
	}

	// CMD_LONG
	void d_MavlinkStream::clComponentArmDisarm(bool bArm, uint8_t mySysID, uint8_t myComID)
	{
		mavlink_command_long_t message{};
		message.command = MAV_CMD_COMPONENT_ARM_DISARM;
		message.confirmation = 0;
		message.param1 = (bArm) ? 1 : 0;
		message.param2 = 0;
		message.param3 = 0;
		message.param4 = 0;
		message.param5 = 0;
		message.param6 = 0;
		message.param7 = 0;

		add<MavCommandLong>(message, mySysID, myComID);

		LOG_I("cmdLongComponentArmDisarm: " + i2str(bArm));
	}

	void d_MavlinkStream::clDoFlightTermination(bool bTerminate, uint8_t mySysID, uint8_t myComID)
	{
		mavlink_command_long_t message{};
		message.command = MAV_CMD_DO_FLIGHTTERMINATION;
		message.confirmation = 0;
		message.param1 = (bTerminate) ? 1 : 0;
		message.param2 = 0;
		message.param3 = 0;
		message.param4 = 0;
		message.param5 = 0;
		message.param6 = 0;
		message.param7 = 0;

		add<MavCommandLong>(message, mySysID, myComID);

		LOG_I("cmdLongFlightTermination: " + i2str(bTerminate));
	}

	void d_MavlinkStream::clDoSetMode(int mode, uint8_t mySysID, uint8_t myComID)
	{
		mavlink_command_long_t message{};
		message.command = MAV_CMD_DO_SET_MODE;
		message.confirmation = 0;
		message.param1 = mode;
		message.param2 = 0;
		message.param3 = 0;
		message.param4 = 0;
		message.param5 = 0;
		message.param6 = 0;
		message.param7 = 0;

		add<MavCommandLong>(message, mySysID, myComID);

		LOG_I("cmdLongDoSetMode: " + i2str(mode));
	}

	void d_MavlinkStream::clDoSetServo(int iServo, int pwm, uint8_t mySysID, uint8_t myComID)
	{
		mavlink_command_long_t message{};
		message.command = MAV_CMD_DO_SET_SERVO;
		message.confirmation = 0;
		message.param1 = iServo;
		message.param2 = static_cast<float>(pwm);
		message.param3 = 0;
		message.param4 = 0;
		message.param5 = 0;
		message.param6 = 0;
		message.param7 = 0;

		add<MavCommandLong>(message, mySysID, myComID);

		LOG_I(
			"cmdLongDoSetServo: servo=" + i2str(static_cast<int>(iServo)) + " pwm=" + i2str(pwm));
	}

	void d_MavlinkStream::clDoSetRelay(int iRelay, bool bRelay, uint8_t mySysID, uint8_t myComID)
	{
		mavlink_command_long_t message{};
		message.command = MAV_CMD_DO_SET_RELAY;
		message.confirmation = 0;
		message.param1 = iRelay;
		message.param2 = (bRelay) ? 1.0 : 0.0;
		message.param3 = 0;
		message.param4 = 0;
		message.param5 = 0;
		message.param6 = 0;
		message.param7 = 0;

		add<MavCommandLong>(message, mySysID, myComID);

		LOG_I(
			"cmdLongDoSetRelay: relay=" + i2str(static_cast<int>(iRelay)) +
		      " relay=" + i2str(static_cast<int>(bRelay)));
	}

	void d_MavlinkStream::clDoSetHome(bool bUseCurrent, float roll, float pitch, float yaw,
	                                  float lat,
	                                  float lon, float alt, uint8_t mySysID, uint8_t myComID)
	{
		mavlink_command_long_t message{};
		message.command = MAV_CMD_DO_SET_HOME;
		message.confirmation = 0;
		message.param1 = (bUseCurrent) ? 1 : 0;
		message.param2 = roll;
		message.param3 = pitch;
		message.param4 = yaw;
		message.param5 = lat;
		message.param6 = lon;
		message.param7 = alt;

		add<MavCommandLong>(message, mySysID, myComID);

		LOG_I("cmdLongSetHome");
	}

	void d_MavlinkStream::clGetHomePosition(uint8_t mySysID, uint8_t myComID)
	{
		mavlink_command_long_t message{};
		message.command = MAV_CMD_GET_HOME_POSITION;
		message.confirmation = 0;
		message.param1 = 0;
		message.param2 = 0;
		message.param3 = 0;
		message.param4 = 0;
		message.param5 = 0;
		message.param6 = 0;
		message.param7 = 0;

		add<MavCommandLong>(message, mySysID, myComID);

		LOG_I("cmdLongGetHomePosition");
	}

	void d_MavlinkStream::clNavSetYawSpeed(float yaw, float speed, float yawMode, uint8_t mySysID,
	                                       uint8_t myComID)
	{
		mavlink_command_long_t message{};
		message.command = MAV_CMD_NAV_SET_YAW_SPEED;
		message.confirmation = 0;
		message.param1 = yaw;
		message.param2 = speed;
		message.param3 = yawMode;
		message.param4 = 0;
		message.param5 = 0;
		message.param6 = 0;
		message.param7 = 0;

		add<MavCommandLong>(message, mySysID, myComID);

		LOG_I("cmdLongDoSetPositionYawTrust: yaw=" + f2str(yaw) + ", speed=" + f2str(speed) +
		      ", yawMode=" + f2str(yawMode));
	}

	void d_MavlinkStream::clNavTakeoff(float alt, uint8_t mySysID, uint8_t myComID)
	{
		mavlink_command_long_t message{};
		message.command = MAV_CMD_NAV_TAKEOFF;
		message.confirmation = 0;
		message.param1 = 0;
		message.param2 = 0;
		message.param3 = 0;
		message.param4 = 0;
		message.param5 = 0;
		message.param6 = 0;
		message.param7 = alt;

		add<MavCommandLong>(message, mySysID, myComID);

		LOG_I("cmdNavTakeoff");
	}

	void d_MavlinkStream::clNavRTL(uint8_t mySysID, uint8_t myComID)
	{
		mavlink_command_long_t message{};
		message.command = MAV_CMD_NAV_RETURN_TO_LAUNCH;
		message.confirmation = 0;
		message.param1 = 0;
		message.param2 = 0;
		message.param3 = 0;
		message.param4 = 0;
		message.param5 = 0;
		message.param6 = 0;
		message.param7 = 0;

		add<MavCommandLong>(message, mySysID, myComID);

		LOG_I("cmdNavRTL");
	}

	void d_MavlinkStream::clSetMessageInterval(float id, float interval, float responseTarget,
	                                           uint8_t mySysID, uint8_t myComID)
	{
		mavlink_command_long_t message{};
		message.command = MAV_CMD_SET_MESSAGE_INTERVAL;
		message.confirmation = 0;
		message.param1 = id;
		message.param2 = interval;
		message.param3 = 0;
		message.param4 = 0;
		message.param5 = 0;
		message.param6 = 0;
		message.param7 = responseTarget;

		add<MavCommandLong>(message, mySysID, myComID);

		LOG_I("cmdSetMessageTarget id = " + i2str(static_cast<int>(id)) +
		      ", interval = " + i2str(static_cast<int>(interval)) +
		      ", responseTarget = " + i2str(static_cast<int>(responseTarget)));
	}

	void d_MavlinkStream::sendSetMsgInterval()
	{
		for (MavMsgBase *pM : m_vpMsgRegistry)
		{
			IF_CONT(pM->getDesiredInterval() < 0); // desired interval not specified
			IF_CONT(pM->bOnTime());

			// MAV_CMD_SET_MESSAGE_INTERVAL uses microseconds on the wire.
			clSetMessageInterval(pM->getID(),
			                     (static_cast<float>(pM->getDesiredInterval())) * kUsPerNs, 0);
		}
	}

	bool d_MavlinkStream::setMsgInterval(int id, int64_t tIntNsec)
	{
		IF_F(id < 0);
		const uint32_t msgID = static_cast<uint32_t>(id);

		for (MavMsgBase *pM : m_vpMsgRegistry)
		{
			IF_CONT(pM->getID() != msgID);

			pM->setDesiredInterval(tIntNsec);
			return true;
		}

		return false;
	}

	uint64_t d_MavlinkStream::getEncodedMsgs(vector<mavlink_message_t> &vMsg, uint64_t tStampFrom)
	{
		std::shared_lock lock(m_sMutexMq);

		vMsg.clear();
		uint64_t tLatest = tStampFrom;
		OPENKAI_RETURN_IF(m_tLastQueued <= tStampFrom, tLatest);
		size_t iMsg = m_iMqSet;
		for (size_t n = 0; n < m_vMsgQueue.size(); ++n)
		{
			const MAV_MSG_TSTAMP &mT = m_vMsgQueue[iMsg];
			if (mT.m_tStamp > tStampFrom)
			{
				vMsg.push_back(mT.m_msgT);
				tLatest = mT.m_tStamp;
			}
			if (++iMsg == m_vMsgQueue.size())
			{
				iMsg = 0;
			}
		}

		return tLatest;
	}

	void d_MavlinkStream::clearMsgQueue(size_t nMb)
	{
		std::unique_lock lock(m_sMutexMq);
		m_vMsgQueue.clear();
		m_iMqSet = 0;

		if (nMb > 0)
		{
			m_nMsgQueue = nMb;
		}
		m_vMsgQueue.resize(m_nMsgQueue);
		// Preserve m_tLastQueued so existing readers survive a clear or resize.
	}

	void d_MavlinkStream::addMsgQueueLocked(const MAV_MSG_TSTAMP &mT)
	{
		MAV_MSG_TSTAMP &queued = m_vMsgQueue[m_iMqSet];

		queued.m_msgT = mT.m_msgT;
		queued.m_tStamp = std::max(getTns(), m_tLastQueued + 1);
		m_tLastQueued = queued.m_tStamp;

		if (++m_iMqSet == m_vMsgQueue.size())
		{
			m_iMqSet = 0;
		}
	}

}
