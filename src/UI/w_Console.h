/*
 * w_Console.h
 *
 *  Created on: Oct 13, 2019
 *      Author: Kai Yan
 */

#ifndef OPENKAI_UI_W_CONSOLE_H
#define OPENKAI_UI_W_CONSOLE_H

#include "../Base/w_ModuleBase.h"

namespace kai
{

	class w_Console : public w_ModuleBase
	{
	public:
		w_Console();
		virtual ~w_Console();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void);
		virtual void stop(void);

		void addMsg(const string &msg, int iLine = 1);
		void addMsg(const string &msg, int iCol, int iX, int iLine = 0);

	protected:
		void updateConsole(void);
		virtual void update(void);
		static void *getUpdate(void *pInstance)
		{
			((w_Console *)pInstance)->update();
			return NULL;
		}

	protected:
		bool m_bInitialized = false;
		vector<Base *> m_vpB;
		int m_iY = 0;
	};

}
#endif
