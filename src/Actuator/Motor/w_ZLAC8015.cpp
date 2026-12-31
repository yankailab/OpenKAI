// Created on: June 22, 2020
// Author: yankai
#include "w_ZLAC8015.h"

namespace kai
{

	w_ZLAC8015::w_ZLAC8015()
	{
		m_id = 1;
		m_ieReadStatus.init(50000);
	}

	w_ZLAC8015::~w_ZLAC8015()
	{
	}

	bool w_ZLAC8015::loadConfig(void)
	{
		IF_F(!this->w_ActuatorBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "iMode", m_iMode);
		jKv(config, "tIntReadStatus", m_ieReadStatus.m_tInterval);

		return true;
	}

	bool w_ZLAC8015::saveConfig(bool bExport)
	{
		IF_F(!w_ActuatorBase::saveConfig(false));

		json &config = *m_pJ;
		config["iMode"] = m_iMode;
		config["tIntReadStatus"] = m_ieReadStatus.m_tInterval;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_ZLAC8015::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ActuatorBase::link(pM));
		const json &config = *m_pJ;

		string instanceName = "";
		jKv(config, "w_Modbus", instanceName);
		m_pMB = static_cast<w_Modbus *>(pM->findModule(instanceName));
		IF_Le_F(!m_pMB, "_Modbuse not found: " + instanceName);

		return true;
	}

	bool w_ZLAC8015::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_ZLAC8015::check(void)
	{
		NULL_F(m_pMB);
		IF_F(!m_pMB->bOpen());

		return this->w_ActuatorBase::check();
	}

	bool w_ZLAC8015::setMode(void)
	{
		IF_F(!check());

		IF_F(m_pMB->writeRegister(m_id, 0x2032, m_iMode) != 1);

		return true;
	}

	bool w_ZLAC8015::setSpeed(void)
	{
		IF_F(!check());

		const int16_t speed = m_speed.getTarget();
		IF_F(m_pMB->writeRegister(m_id, 0x203A, speed) != 1);

		return true;
	}

	bool w_ZLAC8015::setAccel(void)
	{
		IF_F(!check());

		const uint16_t acceleration = m_acceleration.getTarget();
		IF_F(m_pMB->writeRegister(m_id, 0x2037, acceleration) != 1);

		return true;
	}

	bool w_ZLAC8015::setBrake(void)
	{
		IF_F(!check());

		const uint16_t brake = m_brake.getTarget();
		IF_F(m_pMB->writeRegister(m_id, 0x2038, brake) != 1);

		return true;
	}

	bool w_ZLAC8015::bComplete(void)
	{
		IF_F(!check());

		uint16_t registerValue;
		const int result = m_pMB->readRegisters(m_id, 12, 1, &registerValue);
		IF_F(result != 1);

		return (registerValue == 1) ? true : false;
	}

	bool w_ZLAC8015::stopMove(void)
	{
		IF_F(!check());

		IF_F(m_pMB->writeBit(m_id, 3, true) != 1);
		return true;
	}

	bool w_ZLAC8015::readStatus(void)
	{
		IF_F(!check());
		OPENKAI_RETURN_IF(!m_ieReadStatus.update(m_pT->getTfromNs()), true);

		uint16_t pB[2];
		const int result = m_pMB->readRegisters(m_id, 0x202C, 1, pB);
		IF_F(result != 1);

		// int p = OPENKAI_MAKE32(pB[0], pB[1]);
		const int16_t position = pB[0];

		m_position.set(position);

		return true;
	}

	bool w_ZLAC8015::clearAlarm(void)
	{
		IF_F(!check());
		OPENKAI_RETURN_IF(!m_ieReadStatus.update(m_pT->getTfromNs()), true);

		const int result = m_pMB->writeRegister(m_id, 0x2031, 0x06); // clear alarm
		IF_F(result != 1);

		return true;
	}

	void w_ZLAC8015::setup(void)
	{
		IF_(!setMode());
		IF_(!setAccel());
		IF_(!setBrake());
		// IF_(!setPower(true));

		m_bfStatus.set(actuator_ready);
	}

	// bool w_ZLAC8015::setPower(bool bON)
	// {
	// 	IF_F(!check());
	// 	OPENKAI_RETURN_IF(bON == m_bPower, true);

	// 	if (bON)
	// 	{
	// 		IF_F(m_pMB->writeRegister(m_id, 0x2031, 0x08) != 1);
	// 		m_bPower = true;
	// 	}
	// 	else
	// 	{
	// 		IF_F(m_pMB->writeRegister(m_id, 0x2031, 0x07) != 1);
	// 		m_bPower = false;
	// 	}

	// 	return true;
	// }

	void w_ZLAC8015::updateMove(void)
	{
		IF_(!check());

		setSpeed();
	}

	void w_ZLAC8015::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			if (!m_bfStatus.readBit(actuator_ready))
			{
				setup();
			}
			else
			{
				readStatus();
				clearAlarm();
				updateMove();
			}
		}
	}

}
