/*
 * _ZLAC8015D.h
 *
 *  Created on: June 22, 2020
 *      Author: yankai
 */

#ifndef OpenKAI_src_Actuator__ZLAC8015D_H_
#define OpenKAI_src_Actuator__ZLAC8015D_H_

#include "../../Protocol/_Modbus.h"
#include "../w_ActuatorBase.h"

namespace kai
{

	class _ZLAC8015D : public w_ActuatorBase
	{
	public:
		_ZLAC8015D();
		~_ZLAC8015D();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void);
		virtual bool check(void);

	protected:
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
			((_ZLAC8015D *)This)->update();
			return NULL;
		}

	protected:
		_Modbus *m_pMB = nullptr;
		int m_iMode = 3; // speed control
	};

}
#endif
