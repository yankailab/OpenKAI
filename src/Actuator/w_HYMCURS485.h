// w_HYMCURS485.h
// Created on: June 22, 2020
// Author: yankai

#ifndef OPENKAI_ACTUATOR_W_HYMCURS485_H
#define OPENKAI_ACTUATOR_W_HYMCURS485_H

#include "../Protocol/w_Modbus.h"
#include "w_ActuatorBase.h"

#include <cstdint>

namespace kai
{

	struct HYMCU_MODBUS_ADDR
	{
		// default for DRV8825
		uint16_t m_setDPR = 4;
		uint16_t m_setDist = 9;
		uint16_t m_setDir = 11;
		uint16_t m_setSpd = 8;
		uint16_t m_setAcc = 2;
		uint16_t m_setSlaveID = 16;
		uint16_t m_setBaudL = 73;
		uint16_t m_setBaudH = 74;

		uint16_t m_bComplete = 12;
		uint16_t m_readStat = 22;

		uint16_t m_run = 7;
		uint16_t m_stop = 3;
		uint16_t m_resPos = 10;
		uint16_t m_saveData = 0;
	};

	class w_HYMCURS485 : public w_ActuatorBase
	{
	public:
		w_HYMCURS485();
		~w_HYMCURS485() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;

	protected:
		bool setSlaveID(uint16_t iSlave);
		bool setBaudrate(uint32_t baudrate);
		bool saveData(void);

		bool setDistPerRound(int32_t dpr);
		bool setPos(void);
		bool setSpeed(void);
		bool setAccel(void);
		bool setBrake(void);
		bool resetPos(void);
		bool bComplete(void);

		bool move(void);
		bool stopMove(void);
		bool initPos(void);

		bool readStatus(void);
		void updateMove(void);

	private:
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_HYMCURS485 *>(pInstance))->update();
			return nullptr;
		}

	protected:
		w_Modbus *m_pMB = nullptr;
		int m_iSlave = 1;
		int32_t m_dpr = 1; // distance per round

		HYMCU_MODBUS_ADDR m_addr;
		int32_t m_dInit = 20;
		uint32_t m_cmdInt = 50000;
	};

}
#endif
