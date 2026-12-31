/*
 *  Created on: Sept 21, 2022
 *      Author: yankai
 */
#include "w_ZDMotor.h"

namespace kai
{

	w_ZDMotor::w_ZDMotor()
	{
		m_id = 1;
	}

	w_ZDMotor::~w_ZDMotor()
	{
	}

	bool w_ZDMotor::loadConfig(void)
	{
		IF_F(!this->w_ActuatorBase::loadConfig());
		const json &j = *m_pJ;

		jKv(j, "iMode", m_iMode);

		return true;
	}

	bool w_ZDMotor::saveConfig(bool bExport)
	{
		IF_F(!w_ActuatorBase::saveConfig(false));

		json &j = *m_pJ;
		j["iMode"] = m_iMode;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_ZDMotor::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ActuatorBase::link(pM));
		const json &j = *m_pJ;

		string n = "";
		jKv(j, "w_Modbus", n);
		m_pMB = static_cast<w_Modbus *>(pM->findModule(n));
		IF_Le_F(!m_pMB, "_Modbuse not found: " + n);

		return true;
	}

	bool w_ZDMotor::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_ZDMotor::check(void)
	{
		NULL_F(m_pMB);
		IF_F(!m_pMB->bOpen());

		return this->w_ActuatorBase::check();
	}

	void w_ZDMotor::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			if (!m_bfStatus.b(actuator_ready))
			{
				setup();
			}
			else
			{
				//				readStatus();
				clearAlarm();
				updateMove();
			}
		}
	}

	void w_ZDMotor::setup(void)
	{
		// IF_(!setMode());
		// IF_(!setAccel());
		// IF_(!setBrake());
		// IF_(!power(true));

		m_bfStatus.set(actuator_ready);
	}

	bool w_ZDMotor::setPower(bool bON)
	{
		// IF_F(!check());
		// OPENKAI_RETURN_IF(bON == m_bPower, true);

		// if (bON)
		// {
		// 	IF_F(m_pMB->writeRegister(m_id, 0x2031, 0x08) != 1);
		// 	m_bPower = true;
		// }
		// else
		// {
		// 	IF_F(m_pMB->writeRegister(m_id, 0x2031, 0x07) != 1);
		// 	m_bPower = false;
		// }

		return true;
	}

	void w_ZDMotor::updateMove(void)
	{
		IF_(!check());

		setSpeed();
	}

	bool w_ZDMotor::setMode(void)
	{
		IF_F(!check());

		IF_F(m_pMB->writeRegister(m_id, 0x2032, m_iMode) != 1);

		return true;
	}

	bool w_ZDMotor::setAccel(void)
	{
		IF_F(!check());

		uint16_t v = m_a.getTarget();
		IF_F(m_pMB->writeRegister(m_id, 0x2037, v) != 1);

		return true;
	}

	bool w_ZDMotor::setBrake(void)
	{
		IF_F(!check());

		uint16_t v = m_b.getTarget();
		IF_F(m_pMB->writeRegister(m_id, 0x2038, v) != 1);

		return true;
	}

	bool w_ZDMotor::setSpeed(void)
	{
		IF_F(!check());

		uint16_t v = m_s.getTarget();
		int16_t d = (v >= 0) ? 1 : 2;
		IF_F(m_pMB->writeRegister(m_id, 0x2000, d) != 1);
		IF_F(m_pMB->writeRegister(m_id, 0x2001, abs(v)) != 1);

		return true;
	}

	bool w_ZDMotor::stopMove(void)
	{
		IF_F(!check());

		IF_F(m_pMB->writeBit(m_id, 3, true) != 1);
		return true;
	}

	bool w_ZDMotor::bComplete(void)
	{
		IF_F(!check());

		uint16_t b;
		int r = m_pMB->readRegisters(m_id, 12, 1, &b);
		IF_F(r != 1);

		return (b == 1) ? true : false;
	}

	bool w_ZDMotor::readStatus(void)
	{
		IF_F(!check());
		OPENKAI_RETURN_IF(!m_ieReadStatus.update(m_pT->getTfromNs()), true);

		uint16_t pB[2];
		int r = m_pMB->readRegisters(m_id, 0x202C, 1, pB);
		IF_F(r != 1);

		//	int p = OPENKAI_MAKE32(pB[0], pB[1]);
		int16_t p = pB[0];
		m_p.set(p);

		return true;
	}

	bool w_ZDMotor::clearAlarm(void)
	{
		IF_F(!check());
		//		OPENKAI_RETURN_IF(!m_ieReadStatus.update(m_pT->getTfromNs()));

		IF_F(m_pMB->writeRegister(m_id, 0x2000, 0x07) != 1);

		return true;
	}

}
