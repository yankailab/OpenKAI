/*
 * w_ZDMotor.h
 *
 *  Created on: Sept 21, 2022
 *      Author: yankai
 */

#ifndef OPENKAI_ACTUATOR_MOTOR_W_ZD_MOTOR_H
#define OPENKAI_ACTUATOR_MOTOR_W_ZD_MOTOR_H

#include "../../Protocol/w_Modbus.h"
#include "../w_ActuatorBase.h"

namespace kai
{

	class w_ZDMotor : public w_ActuatorBase
	{
	public:
		w_ZDMotor();
		~w_ZDMotor() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;

	protected:
		bool setPower(bool bON);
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

	private:
		virtual void update(void) override;
		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_ZDMotor *>(pInstance))->update();
			return nullptr;
		}

	protected:
		w_Modbus *m_pMB = nullptr;
		int m_iMode = 3; // speed control
	};

}
#endif
