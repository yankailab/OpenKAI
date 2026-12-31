// Created on: May 16, 2019
// Author: yankai
#include "w_OrientalMotor.h"

namespace kai
{

	w_OrientalMotor::w_OrientalMotor()
	{
	}

	w_OrientalMotor::~w_OrientalMotor()
	{
	}

	bool w_OrientalMotor::loadConfig(void)
	{
		IF_F(!this->w_ActuatorBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "iData", m_iData);

		return true;
	}

	bool w_OrientalMotor::saveConfig(bool bExport)
	{
		IF_F(!w_ActuatorBase::saveConfig(false));

		json &config = *m_pJ;
		config["iData"] = m_iData;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_OrientalMotor::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ActuatorBase::link(pM));
		const json &config = *m_pJ;

		string instanceName = "";
		jKv(config, "w_Modbus", instanceName);
		m_pMB = static_cast<w_Modbus *>(pM->findModule(instanceName));
		IF_Le_F(!m_pMB, "w_Modbus not found: " + instanceName);

		return true;
	}

	bool w_OrientalMotor::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_OrientalMotor::check(void)
	{
		NULL_F(m_pMB);
		IF_F(!m_pMB->bOpen());

		return this->w_ActuatorBase::check();
	}

	bool w_OrientalMotor::clearAlarm(void)
	{
		IF_F(!check());

		uint16_t pB[2];
		pB[0] = 1 << 7;
		pB[1] = 0;
		return (m_pMB->writeRegisters(m_id, 125, 1, pB) == 1);
	}

	bool w_OrientalMotor::readStatus(void)
	{
		IF_F(!check());

		uint16_t pB[18];
		const int nB = 6;
		const int nR = m_pMB->readRegisters(m_id, 204, nB, pB);
		IF_F(nR != nB);

		const int32_t position = OPENKAI_MAKE32(pB[0], pB[1]);
		const int32_t speed = OPENKAI_MAKE32(pB[4], pB[5]);

		m_position.set(position);
		m_speed.set(speed);

		LOG_I("step: " + f2str(m_position.get()) + ", speed: " + f2str(m_speed.get()));

		return true;
	}

	bool w_OrientalMotor::setPos(void)
	{
		IF_F(!check());

		const int32_t step = m_position.getTarget();
		const int32_t speed = m_speed.getTarget();
		const int32_t accel = m_acceleration.getTarget();
		const int32_t brake = m_brake.getTarget();
		const int32_t current = m_current.getTarget();

		// create the command
		uint16_t pB[18];
		// 88
		pB[0] = 0;
		pB[1] = m_iData;
		pB[2] = 0;
		pB[3] = 1;
		// 92
		pB[4] = OPENKAI_HIGH16(step);
		pB[5] = OPENKAI_LOW16(step);
		pB[6] = OPENKAI_HIGH16(speed);
		pB[7] = OPENKAI_LOW16(speed);

		// 96
		pB[8] = OPENKAI_HIGH16(accel);
		pB[9] = OPENKAI_LOW16(accel);
		pB[10] = OPENKAI_HIGH16(brake);
		pB[11] = OPENKAI_LOW16(brake);
		pB[12] = OPENKAI_HIGH16(current);
		pB[13] = OPENKAI_LOW16(current);
		pB[14] = 0;
		pB[15] = 1;
		pB[16] = 0;
		pB[17] = 0;

		return (m_pMB->writeRegisters(m_id, 88, 18, pB) == 18);
	}

	bool w_OrientalMotor::setSpeed(void)
	{
		IF_F(!check());

		int32_t step = 0;
		uint8_t dMode = 1;
		const int32_t speed = m_speed.getTarget();
		Vector2f vRange = m_position.getRange();
		if (speed > 0)
		{
			step = vRange.y();
		}
		else if (speed < 0)
		{
			step = vRange.x();
		}
		else
		{
			dMode = 3;
		}

		const int32_t accel = m_acceleration.getTarget();
		const int32_t brake = m_brake.getTarget();
		const int32_t current = m_current.getTarget();

		// create the command
		uint16_t pB[18];
		// 88
		pB[0] = 0;
		pB[1] = m_iData;
		pB[2] = 0;
		pB[3] = dMode;
		// 92
		pB[4] = OPENKAI_HIGH16(step);
		pB[5] = OPENKAI_LOW16(step);
		pB[6] = OPENKAI_HIGH16(speed);
		pB[7] = OPENKAI_LOW16(speed);

		// 96
		pB[8] = OPENKAI_HIGH16(accel);
		pB[9] = OPENKAI_LOW16(accel);
		pB[10] = OPENKAI_HIGH16(brake);
		pB[11] = OPENKAI_LOW16(brake);
		pB[12] = OPENKAI_HIGH16(current);
		pB[13] = OPENKAI_LOW16(current);
		pB[14] = 0;
		pB[15] = 1;
		pB[16] = 0;
		pB[17] = 0;

		return (m_pMB->writeRegisters(m_id, 88, 18, pB) == 18);
	}

	void w_OrientalMotor::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();
			const uint64_t startNs = m_pT->getTfromNs();

			clearAlarm();

			if (!m_ieReadStatus.update(startNs))
			{
				readStatus();
			}

			if (m_ieSendCMD.update(startNs))
			{
				if (!setPos())
				{
					m_ieSendCMD.reset();
				}

				if (!setSpeed())
				{
					m_ieSendCMD.reset();
				}
			}
		}
	}

}
