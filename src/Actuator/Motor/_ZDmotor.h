/*
 * _ZDmotor.h
 *
 *  Created on: Sept 21, 2022
 *      Author: yankai
 */

#ifndef OpenKAI_src_Actuator__ZDmotor_H_
#define OpenKAI_src_Actuator__ZDmotor_H_

#include "../../Protocol/_Modbus.h"
#include "../w_ActuatorBase.h"

namespace kai
{

	class _ZDmotor : public w_ActuatorBase
	{
	public:
		_ZDmotor();
		~_ZDmotor();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void);
		virtual bool check(void);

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
		virtual void update(void);
		static void *getUpdate(void *This)
		{
			((_ZDmotor *)This)->update();
			return NULL;
		}

	protected:
		_Modbus *m_pMB = nullptr;
		int m_iMode = 3; // speed control
	};

}
#endif
