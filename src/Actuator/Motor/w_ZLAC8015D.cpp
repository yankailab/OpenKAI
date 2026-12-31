// Created on: June 22, 2020
// Author: yankai
#include "w_ZLAC8015D.h"

namespace kai
{

	w_ZLAC8015D::w_ZLAC8015D()
	{
		m_id = 1;
	}

	w_ZLAC8015D::~w_ZLAC8015D()
	{
	}

	bool w_ZLAC8015D::loadConfig(void)
	{
		IF_F(!this->w_ActuatorBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "iMode", m_iMode);

		return true;
	}

	bool w_ZLAC8015D::saveConfig(bool bExport)
	{
		IF_F(!w_ActuatorBase::saveConfig(false));

		json &config = *m_pJ;
		config["iMode"] = m_iMode;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_ZLAC8015D::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ActuatorBase::link(pM));
		const json &config = *m_pJ;

		string instanceName = "";
		jKv(config, "w_Modbus", instanceName);
		m_pMB = static_cast<w_Modbus *>(pM->findModule(instanceName));
		IF_Le_F(!m_pMB, "_Modbuse not found: " + instanceName);

		return true;
	}

	bool w_ZLAC8015D::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_ZLAC8015D::check(void)
	{
		NULL_F(m_pMB);
		IF_F(!m_pMB->bOpen());

		return this->w_ActuatorBase::check();
	}

	bool w_ZLAC8015D::setMode(void)
	{
		IF_F(!check());

		IF_F(m_pMB->writeRegister(m_id, 0x200D, m_iMode) != 1);

		return true;
	}

	bool w_ZLAC8015D::setSpeed(void)
	{
		IF_F(!check());

		IF_F(m_pMB->writeRegister(m_id, 0x2088, static_cast<int>(m_speed.getTarget())) != 1);
		IF_F(m_pMB->writeRegister(m_id, 0x2089, static_cast<int>(m_speed.getTarget())) != 1);

		return true;
	}

	bool w_ZLAC8015D::setAccel(void)
	{
		IF_F(!check());

		IF_F(m_pMB->writeRegister(m_id, 0x2080, static_cast<int>(m_acceleration.getTarget())) != 1);
		IF_F(m_pMB->writeRegister(m_id, 0x2081, static_cast<int>(m_acceleration.getTarget())) != 1);

		return true;
	}

	bool w_ZLAC8015D::setBrake(void)
	{
		IF_F(!check());

		IF_F(m_pMB->writeRegister(m_id, 0x2082, static_cast<int>(m_brake.getTarget())) != 1);
		IF_F(m_pMB->writeRegister(m_id, 0x2083, static_cast<int>(m_brake.getTarget())) != 1);

		return true;
	}

	bool w_ZLAC8015D::bComplete(void)
	{
		IF_F(!check());

		uint16_t registerValue;
		const int result = m_pMB->readRegisters(m_id, 12, 1, &registerValue);
		IF_F(result != 1);

		return (registerValue == 1) ? true : false;
	}

	bool w_ZLAC8015D::stopMove(void)
	{
		IF_F(!check());

		IF_F(m_pMB->writeBit(m_id, 3, true) != 1);
		return true;
	}

	bool w_ZLAC8015D::readStatus(void)
	{
		IF_F(!check());
		OPENKAI_RETURN_IF(!m_ieReadStatus.update(m_pT->getTfromNs()), true);

		uint16_t pB[2];
		int result;
		int16_t position;

		// TODO: to two channels
		result = m_pMB->readRegisters(m_id, 0x20AB, 1, pB);
		IF_F(result != 1);
		// int p = OPENKAI_MAKE32(pB[0], pB[1]);
		position = pB[0];
		m_position.set(position);

		result = m_pMB->readRegisters(m_id, 0x20AC, 1, pB);
		IF_F(result != 1);
		position = pB[0];
		m_position.set(position);

		return true;
	}

	bool w_ZLAC8015D::clearAlarm(void)
	{
		IF_F(!check());
		OPENKAI_RETURN_IF(!m_ieReadStatus.update(m_pT->getTfromNs()), true);

		const int result = m_pMB->writeRegister(m_id, 0x2031, 0x06); // clear alarm
		IF_F(result != 1);

		return true;
	}

	void w_ZLAC8015D::setup(void)
	{
		IF_(!setMode());
		IF_(!setAccel());
		IF_(!setBrake());
		// IF_(!power(true));
	}

	// bool w_ZLAC8015D::power(bool bON)
	// {
	// 	IF_F(!check());
	// 	OPENKAI_RETURN_IF(bON == m_bPower, true);

	// 	if (bON)
	// 	{
	// 		IF_F(m_pMB->writeRegister(m_id, 0x200E, 0x08) != 1);
	// 		m_bPower = true;
	// 	}
	// 	else
	// 	{
	// 		IF_F(m_pMB->writeRegister(m_id, 0x200E, 0x07) != 1);
	// 		m_bPower = false;
	// 	}

	// 	return true;
	// }

	void w_ZLAC8015D::updateMove(void)
	{
		IF_(!check());

		setSpeed();
	}

	void w_ZLAC8015D::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			// if (!m_bReady)
			// {
			// 	setup();
			// }
			// else
			// {
			// 	readStatus();
			// 	clearAlarm();
			// 	updateMove();
			// }
		}
	}

}
