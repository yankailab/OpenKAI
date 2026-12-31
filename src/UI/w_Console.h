// w_Console.h
// Created on: Oct 13, 2019
// Author: Kai Yan

#ifndef OPENKAI_UI_W_CONSOLE_H
#define OPENKAI_UI_W_CONSOLE_H

#include "../Base/w_ModuleBase.h"

#include <string>
#include <vector>

namespace kai
{

	class w_Console : public w_ModuleBase
	{
	public:
		w_Console();
		virtual ~w_Console() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual void stop(void) override;

		void addMsg(const string &msg, int iLine = 1);
		void addMsg(const string &msg, int iCol, int iX, int iLine = 0);

	protected:
		void updateConsole(void);
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_Console *>(pInstance))->update();
			return nullptr;
		}

	protected:
		bool m_bInitialized = false;
		vector<Base *> m_vpB;
		int m_iY = 0;
	};

}
#endif
