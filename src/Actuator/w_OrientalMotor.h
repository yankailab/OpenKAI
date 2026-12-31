/*
 * w_OrientalMotor.h
 *
 *  Created on: May 16, 2019
 *      Author: yankai
 */

#ifndef OPENKAI_ACTUATOR_W_ORIENTAL_MOTOR_H
#define OPENKAI_ACTUATOR_W_ORIENTAL_MOTOR_H

#include "../Protocol/w_Modbus.h"
#include "w_ActuatorBase.h"

namespace kai
{
	class w_OrientalMotor : public w_ActuatorBase
	{
	public:
		w_OrientalMotor();
		~w_OrientalMotor() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;

	protected:
		bool clearAlarm(void);
		bool readStatus(void);

		bool setPos(void);
		bool setSpeed(void);

	private:
		virtual void update(void) override;
		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_OrientalMotor *>(pInstance))->update();
			return nullptr;
		}

	protected:
		w_Modbus *m_pMB = nullptr;
		int m_iData = 0;
	};

}
#endif
