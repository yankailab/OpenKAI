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
		virtual ~w_ADIOEBYTE() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		void stop(void) override;
		virtual bool check(void) override;
		virtual void close(void);
		virtual void console(void *pConsole) override;

		virtual bool open(void);

	protected:
		virtual void updateW(void) override;
		virtual void updateR(void) override;

		virtual void update(void) override;
		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_ADIOEBYTE *>(pInstance))->update();
			return nullptr;
		}

	protected:
		w_Modbus *m_pMB = nullptr;
		int m_iID = 32;
	};

}
#endif
