/*
 * w_ZLAC8015.h
 *
 *  Created on: June 22, 2020
 *      Author: yankai
 */

#ifndef OPENKAI_ACTUATOR_MOTOR_W_ZLAC8015_H
#define OPENKAI_ACTUATOR_MOTOR_W_ZLAC8015_H

#include "../../Protocol/w_Modbus.h"
#include "../w_ActuatorBase.h"

namespace kai
{

	class w_ZLAC8015 : public w_ActuatorBase
	{
	public:
		w_ZLAC8015();
		~w_ZLAC8015() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;

	private:
//		bool setPower(bool bON);
		bool setMode(void);
		bool setSpeed(void);
		bool setAccel(void);
		bool setBrake(void);

		bool bComplete(void);
		bool stopMove(void);
		bool setSlave(int iSlave);
		bool readStatus(void);
		bool clearAlarm(void);

		void setup(void);

		void updateMove(void);
		virtual void update(void) override;
		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_ZLAC8015 *>(pInstance))->update();
			return nullptr;
		}

	private:
		w_Modbus *m_pMB = nullptr;
		int m_iMode = 3;

		INTERVAL_EVENT m_ieReadStatus;
	};

}
#endif
