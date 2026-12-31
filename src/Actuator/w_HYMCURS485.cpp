// Created on: June 22, 2020
// Author: yankai
#include "w_HYMCURS485.h"

namespace kai
{

	w_HYMCURS485::w_HYMCURS485()
	{
	}

	w_HYMCURS485::~w_HYMCURS485()
	{
	}

	bool w_HYMCURS485::loadConfig(void)
	{
		IF_F(!this->w_ActuatorBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "iSlave", m_iSlave);
		jKv(config, "dpr", m_dpr);
		jKv(config, "dInit", m_dInit);
		jKv(config, "cmdInt", m_cmdInt);

		const json *pJa = jK(config, "addr");
		if (pJa && pJa->is_object())
		{
			const json &ja = *pJa;
			jKv(ja, "setDPR", m_addr.m_setDPR);
			jKv(ja, "setDist", m_addr.m_setDist);
			jKv(ja, "setDir", m_addr.m_setDir);
			jKv(ja, "setSpd", m_addr.m_setSpd);
			jKv(ja, "setAcc", m_addr.m_setAcc);
			jKv(ja, "setSlaveID", m_addr.m_setSlaveID);
			jKv(ja, "setBaudL", m_addr.m_setBaudL);
			jKv(ja, "setBaudH", m_addr.m_setBaudH);

			jKv(ja, "bComplete", m_addr.m_bComplete);
			jKv(ja, "readStat", m_addr.m_readStat);
			jKv(ja, "run", m_addr.m_run);
			jKv(ja, "stop", m_addr.m_stop);
			jKv(ja, "resPos", m_addr.m_resPos);
			jKv(ja, "saveData", m_addr.m_saveData);
		}

		return true;
	}

	bool w_HYMCURS485::saveConfig(bool bExport)
	{
		IF_F(!w_ActuatorBase::saveConfig(false));

		json &config = *m_pJ;
		config["iSlave"] = m_iSlave;
		config["dpr"] = m_dpr;
		config["dInit"] = m_dInit;
		config["cmdInt"] = m_cmdInt;

		json &addr = config["addr"];
		if (!addr.is_object())
		{
			addr = json::object();
		}
		addr["setDPR"] = m_addr.m_setDPR;
		addr["setDist"] = m_addr.m_setDist;
		addr["setDir"] = m_addr.m_setDir;
		addr["setSpd"] = m_addr.m_setSpd;
		addr["setAcc"] = m_addr.m_setAcc;
		addr["setSlaveID"] = m_addr.m_setSlaveID;
		addr["setBaudL"] = m_addr.m_setBaudL;
		addr["setBaudH"] = m_addr.m_setBaudH;
		addr["bComplete"] = m_addr.m_bComplete;
		addr["readStat"] = m_addr.m_readStat;
		addr["run"] = m_addr.m_run;
		addr["stop"] = m_addr.m_stop;
		addr["resPos"] = m_addr.m_resPos;
		addr["saveData"] = m_addr.m_saveData;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_HYMCURS485::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ActuatorBase::link(pM));
		const json &config = *m_pJ;

		string instanceName = "";
		jKv(config, "w_Modbus", instanceName);
		m_pMB = static_cast<w_Modbus *>(pM->findModule(instanceName));
		IF_Le_F(!m_pMB, "w_Modbus not found: " + instanceName);

		return true;
	}

	bool w_HYMCURS485::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_HYMCURS485::check(void)
	{
		NULL_F(m_pMB);
		IF_F(!m_pMB->bOpen());

		return this->w_ActuatorBase::check();
	}

	bool w_HYMCURS485::setSlaveID(uint16_t iSlave)
	{
		IF_F(!check());

		IF_F(m_pMB->writeRegisters(m_iSlave, m_addr.m_setSlaveID, 1, &iSlave) != 1);
		m_pT->sleepT(m_cmdInt);

		return true;
	}

	bool w_HYMCURS485::setBaudrate(uint32_t baudrate)
	{
		IF_F(!check());

		uint16_t bd;
		bd = baudrate & 0xFFFF;
		IF_F(m_pMB->writeRegisters(m_iSlave, m_addr.m_setBaudL, 1, &bd) != 1);
		bd = baudrate >> 16;
		IF_F(m_pMB->writeRegisters(m_iSlave, m_addr.m_setBaudH, 1, &bd) != 1);
		m_pT->sleepT(m_cmdInt);

		return true;
	}

	bool w_HYMCURS485::saveData(void)
	{
		IF_F(!check());

		IF_F(m_pMB->writeBit(m_iSlave, m_addr.m_saveData, true) != 1);
		m_pT->sleepT(m_cmdInt);
		return true;
	}

	bool w_HYMCURS485::setDistPerRound(int32_t dpr)
	{
		IF_F(!check());

		uint16_t pB[2];
		pB[0] = OPENKAI_HIGH16(dpr);
		pB[1] = OPENKAI_LOW16(dpr);
		IF_F(m_pMB->writeRegisters(m_iSlave, m_addr.m_setDPR, 2, pB) != 2);
		m_pT->sleepT(m_cmdInt);

		return true;
	}

	bool w_HYMCURS485::setPos(void)
	{
		IF_F(!check());

		ACTUATOR_V *pP = pos();
		const int32_t step = pP->getDtarget();
		// int32_t step = m_pA->m_position.m_vTarget;
		IF_F(step == 0);
		const int32_t ds = abs(step);

		uint16_t pB[2];
		pB[0] = OPENKAI_HIGH16(ds);
		pB[1] = OPENKAI_LOW16(ds);
		IF_F(m_pMB->writeRegisters(m_iSlave, m_addr.m_setDist, 2, pB) != 2);
		m_pT->sleepT(m_cmdInt);

		pB[0] = (step > 0) ? 0 : 1;
		IF_F(m_pMB->writeRegisters(m_iSlave, m_addr.m_setDir, 1, pB) != 1);
		m_pT->sleepT(m_cmdInt);

		return true;
	}

	bool w_HYMCURS485::setSpeed(void)
	{
		IF_F(!check());

		ACTUATOR_V *pS = speed();
		uint16_t speedValue = pS->getTarget();
		IF_F(m_pMB->writeRegisters(m_iSlave, m_addr.m_setSpd, 1, &speedValue) != 1);
		m_pT->sleepT(m_cmdInt);

		return true;
	}

	bool w_HYMCURS485::setAccel(void)
	{
		IF_F(!check());

		ACTUATOR_V *pA = accel();
		uint16_t acceleration = pA->getTarget();
		IF_F(m_pMB->writeRegisters(m_iSlave, m_addr.m_setAcc, 1, &acceleration) != 1);
		m_pT->sleepT(m_cmdInt);

		return true;
	}

	bool w_HYMCURS485::setBrake(void)
	{
		IF_F(!check());

		return true;
	}

	bool w_HYMCURS485::resetPos(void)
	{
		IF_F(!check());

		IF_F(m_pMB->writeBit(m_iSlave, m_addr.m_resPos, true) != 1);
		m_pT->sleepT(m_cmdInt);

		ACTUATOR_V *pP = pos();
		pP->set(0);

		return true;
	}

	bool w_HYMCURS485::bComplete(void)
	{
		IF_F(!check());

		uint16_t registerValue;
		const int result = m_pMB->readRegisters(m_iSlave, m_addr.m_bComplete, 1, &registerValue);
		IF_F(result != 1);
		m_pT->sleepT(m_cmdInt);

		return (registerValue == 1) ? true : false;
	}

	bool w_HYMCURS485::move(void)
	{
		IF_F(!check());

		IF_F(m_pMB->writeBit(m_iSlave, m_addr.m_run, true) != 1);
		m_pT->sleepT(m_cmdInt);
		return true;
	}

	bool w_HYMCURS485::stopMove(void)
	{
		IF_F(!check());

		IF_F(m_pMB->writeBit(m_iSlave, m_addr.m_stop, true) != 1);
		m_pT->sleepT(m_cmdInt);
		return true;
	}

	bool w_HYMCURS485::initPos(void)
	{
		IF_F(!check());
		IF_F(!setDistPerRound(m_dpr));

		if (m_dInit != 0)
		{
			uint16_t pB[2];
			const int32_t ds = abs(m_dInit);
			pB[0] = OPENKAI_HIGH16(ds);
			pB[1] = OPENKAI_LOW16(ds);
			IF_F(m_pMB->writeRegisters(m_iSlave, m_addr.m_setDist, 2, pB) != 2);
			m_pT->sleepT(m_cmdInt);

			pB[0] = (m_dInit > 0) ? 0 : 1;
			IF_F(m_pMB->writeRegisters(m_iSlave, m_addr.m_setDir, 1, pB) != 1);
			m_pT->sleepT(m_cmdInt);

			IF_F(!setSpeed());
			IF_F(!setAccel());
			IF_F(!move());

			while (!bComplete())
			{
				;
			}

			pB[0] = (m_dInit > 0) ? 1 : 0;
			IF_F(m_pMB->writeRegisters(m_iSlave, m_addr.m_setDir, 1, pB) != 1);
			m_pT->sleepT(m_cmdInt);

			IF_F(!move());

			while (!bComplete())
			{
				;
			}
		}

		while (!resetPos())
		{
			;
		}

		return true;
	}

	bool w_HYMCURS485::readStatus(void)
	{
		IF_F(!check());
		OPENKAI_RETURN_IF(!m_ieReadStatus.update(m_pT->getTfromNs()), true);

		uint16_t pB[2];
		const int result = m_pMB->readRegisters(m_iSlave, m_addr.m_readStat, 2, pB);
		IF_F(result != 2);
		m_pT->sleepT(m_cmdInt);

		ACTUATOR_V *pP = pos();
		// int p = OPENKAI_MAKE32(pB[0], pB[1]);
		const int16_t position = pB[1];
		pP->set(position);

		return true;
	}

	void w_HYMCURS485::updateMove(void)
	{
		IF_(!check());

		IF_(!bComplete()); // Moving
		IF_(!readStatus());
		IF_(!setPos());
		IF_(!setSpeed());
		IF_(!setAccel());
		move();
	}

	void w_HYMCURS485::update(void)
	{
		// setSlaveID(3);
		//  setBaudrate(115200);
		//  saveData();

		while (!initPos())
		{
			;
		}

		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			if (!m_bfSet.readBit(actuator_move, true))
			{
				while (!stopMove())
				{
					;
				}
				while (!readStatus())
				{
					;
				}
				pos()->setTargetCurrent();
			}

			// m_pA->m_position.m_vTarget = -m_pA->m_position.m_vTarget;

			updateMove();
		}
	}

}
