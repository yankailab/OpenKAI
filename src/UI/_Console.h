/*
 * _Console.h
 *
 *  Created on: Oct 13, 2019
 *      Author: Kai Yan
 */

#ifndef OpenKAI_src_UI__Console_H_
#define OpenKAI_src_UI__Console_H_

#include "../Base/w_ModuleBase.h"

namespace kai
{

	class _Console : public w_ModuleBase
	{
	public:
		_Console();
		virtual ~_Console();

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
		static void *getUpdate(void *This)
		{
			((_Console *)This)->update();
			return NULL;
		}

	protected:
		bool m_bInitialized = false;
		vector<Base *> m_vpB;
		int m_iY = 0;
	};

}
#endif
