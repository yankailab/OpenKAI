// Created on: Nov 8, 2025
// Author: yankai
#include "w_IAI.h"

namespace kai
{

	w_IAI::w_IAI()
	{
	}

	w_IAI::~w_IAI()
	{
	}

	bool w_IAI::loadConfig(void)
	{
		IF_F(!this->w_ActuatorBase::loadConfig());

		return true;
	}

	bool w_IAI::saveConfig(bool bExport)
	{
		IF_F(!w_ActuatorBase::saveConfig(false));

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_IAI::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ActuatorBase::link(pM));
		const json &config = *m_pJ;

		string instanceName = "";
		jKv(config, "w_Modbus", instanceName);
		m_pMB = static_cast<w_Modbus *>(pM->findModule(instanceName));
		IF_Le_F(!m_pMB, "w_Modbus not found: " + instanceName);

		return true;
	}

	bool w_IAI::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_IAI::check(void)
	{
		NULL_F(m_pMB);
		IF_F(!m_pMB->bOpen());

		return this->w_ActuatorBase::check();
	}

	bool w_IAI::iaiClearAlarm(void)
	{
		IF_F(!check());

		uint8_t pB[10];
		pB[0] = m_id;
		pB[1] = 0x45;
		pB[2] = 0;
		pB[3] = 0x05;
		pB[4] = 0;
		pB[5] = 0;
		pB[6] = 0;
		pB[7] = 0;
		// pB[8] = 0x59;
		// pB[9] = 0x03;

		const int nR = m_pMB->sendRawRequest(m_id, pB, 8);
		LOG_I("clearAlarm: " + i2str(nR));

		return (nR == 8);
	}

	bool w_IAI::iaiReadStatus(void)
	{
		IF_F(!check());

		// uint16_t pB[18];
		// int nR = 6;
		// int r = m_pMB->readRegisters(m_id, 204, nR, pB);
		// IF_(r != 6);

		// int32_t p = OPENKAI_MAKE32(pB[0], pB[1]);
		// int32_t s = OPENKAI_MAKE32(pB[4], pB[5]);

		// m_position.set(p);
		// m_speed.set(s);

		// LOG_I("step: " + f2str(m_position.get()) + ", speed: " + f2str(m_speed.get()));
		return true;
	}

	bool w_IAI::iaiGotoOrigin(void)
	{
		IF_F(!check());

		uint8_t pB[10];
		pB[0] = m_id;
		pB[1] = 0x45;
		pB[2] = 0;
		pB[3] = 0x0A;
		pB[4] = 0;
		pB[5] = 0x07;
		pB[6] = 0;
		pB[7] = 0;
		// pB[8] = 0xBC;
		// pB[9] = 0xC3;

		const int nR = m_pMB->sendRawRequest(m_id, pB, 8);
		LOG_I("gotoOrigin: " + i2str(nR));

		return (nR == 8);
	}

	bool w_IAI::iaiSetPos(void)
	{
		IF_F(!check());

		const int32_t step = m_position.getTarget();
		const int32_t pErr = m_position.getErrRange();
		const int32_t speed = m_speed.getTarget();
		const int32_t accel = m_acceleration.getTarget();
		// int32_t brake = m_brake.getTarget();
		const int32_t current = m_current.getTarget();

		uint16_t pB[9];
		pB[0] = OPENKAI_HIGH16(step); // 9900 PCMD target position
		pB[1] = OPENKAI_LOW16(step);
		pB[2] = OPENKAI_HIGH16(pErr); // 9902	INP	position width
		pB[3] = OPENKAI_LOW16(pErr);
		pB[4] = OPENKAI_HIGH16(speed); // 9904	VCMD speed
		pB[5] = OPENKAI_LOW16(speed);
		pB[6] = OPENKAI_LOW16(accel); // 9906	ACMD accel
		pB[7] = OPENKAI_LOW16(current); // 9907	PPOW power limit
		pB[8] = 0; // 9908	CTLF control flag

		const int nR = m_pMB->writeRegisters(m_id, 0x9900, 7, pB);
		LOG_I("setPos: " + i2str(nR));

		return (nR == 7);
	}

	bool w_IAI::iaiStopMove(void)
	{
		IF_F(!check());

		// uint16_t pB[9];

		// return (m_pMB->writeRegisters(m_id, 0x9900, 7, pB) == 7);

		return true;
	}

	void w_IAI::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();
			const uint64_t startNs = m_pT->getTfromNs();

			// if (m_ieReadStatus.update(t))
			// {
			// 	readStatus();
			// }

			if (m_bfSet.readBit(actuator_clearAlarm, true))
			{
				iaiClearAlarm();
			}

			if (m_bfSet.readBit(actuator_gotoOrigin, true))
			{
				iaiGotoOrigin();
			}

			if (m_ieSendCMD.update(startNs))
			{
				if (m_bfSet.readBit(actuator_move))
				{
					if (!iaiSetPos())
					{
						m_ieSendCMD.reset();
					}
				}
				else
				{
					if (!iaiStopMove())
					{
						m_ieSendCMD.reset();
					}
				}
			}
		}
	}

}
