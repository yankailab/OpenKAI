/*
 * w_ADIOEBYTE.h
 *
 *  Created on: Jan 7, 2024
 *      Author: yankai
 */

#ifndef OPENKAI_IO_W_ADIOEBYTE_H
#define OPENKAI_IO_W_ADIOEBYTE_H

#include "w_ADIOBase.h"
#include "../Protocol/w_Modbus.h"

namespace kai
{

	class w_ADIOEBYTE : public w_ADIOBase
	{
	public:
		w_ADIOEBYTE();
		virtual ~w_ADIOEBYTE();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void);
		void stop(void) override;
		virtual bool check(void);
		virtual void close(void);
		virtual void console(void *pConsole);

		virtual bool open(void);

	protected:
		virtual void updateW(void);
		virtual void updateR(void);

		virtual void update(void);
		static void *getUpdate(void *pInstance)
		{
			((w_ADIOEBYTE *)pInstance)->update();
			return NULL;
		}

	protected:
		w_Modbus *m_pMB = nullptr;
		int m_iID = 32;
	};

}
#endif
