/*
 * _OrientalMotor.h
 *
 *  Created on: May 16, 2019
 *      Author: yankai
 */

#ifndef OpenKAI_src_Actuator__OrientalMotor_H_
#define OpenKAI_src_Actuator__OrientalMotor_H_

#include "../Protocol/_Modbus.h"
#include "w_ActuatorBase.h"

namespace kai
{
	class _OrientalMotor : public w_ActuatorBase
	{
	public:
		_OrientalMotor();
		~_OrientalMotor();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void);
		virtual bool check(void);

	protected:
		bool clearAlarm(void);
		bool readStatus(void);

		bool setPos(void);
		bool setSpeed(void);

	private:
		virtual void update(void);
		static void *getUpdate(void *This)
		{
			((_OrientalMotor *)This)->update();
			return NULL;
		}

	protected:
		_Modbus *m_pMB = nullptr;
		int m_iData = 0;
	};

}
#endif
