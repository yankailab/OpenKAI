/*
 * _IAI.h
 *
 *  Created on: Nov 8, 2025
 *      Author: yankai
 */

#ifndef OpenKAI_src_Actuator__IAI_H_
#define OpenKAI_src_Actuator__IAI_H_

#include "../Protocol/_Modbus.h"
#include "w_ActuatorBase.h"

namespace kai
{

	class _IAI : public w_ActuatorBase
	{
	public:
		_IAI();
		~_IAI();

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
			((_IAI *)This)->update();
			return NULL;
		}

	protected:
		_Modbus *m_pMB = nullptr;
	};

}
#endif
