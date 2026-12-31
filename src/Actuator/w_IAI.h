/*
 * w_IAI.h
 *
 *  Created on: Nov 8, 2025
 *      Author: yankai
 */

#ifndef OPENKAI_ACTUATOR_W_IAI_H
#define OPENKAI_ACTUATOR_W_IAI_H

#include "../Protocol/w_Modbus.h"
#include "w_ActuatorBase.h"

namespace kai
{

	class w_IAI : public w_ActuatorBase
	{
	public:
		w_IAI();
		~w_IAI();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void);
		virtual bool check(void);

	protected:
		bool IAIclearAlarm(void);
		bool IAIreadStatus(void);
		bool IAIgotoOrigin(void);
		bool IAIsetPos(void);
		bool IAIstopMove(void);

	private:
		virtual void update(void);
		static void *getUpdate(void *This)
		{
			((w_IAI *)This)->update();
			return NULL;
		}

	protected:
		w_Modbus *m_pMB = nullptr;
	};

}
#endif
