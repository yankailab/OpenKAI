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
		~w_IAI() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;

	protected:
		bool iaiClearAlarm(void);
		bool iaiReadStatus(void);
		bool iaiGotoOrigin(void);
		bool iaiSetPos(void);
		bool iaiStopMove(void);

	private:
		virtual void update(void) override;
		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_IAI *>(pInstance))->update();
			return nullptr;
		}

	protected:
		w_Modbus *m_pMB = nullptr;
	};

}
#endif
