// w_ModuleBase.h
// Created on: Feb 2, 2021
// Author: yankai

#ifndef OPENKAI_BASE_W_MODULE_BASE_H
#define OPENKAI_BASE_W_MODULE_BASE_H

#include "../Instance/InstanceMgr.h"
#include "w_Thread.h"

#include <string>

#define OPENKAI_ON_PAUSE          \
	if (m_pT->bOnPause()) \
	{                     \
		onPause();        \
	}

#define OPENKAI_ON_RESUME          \
	if (m_pT->bOnResume()) \
	{                      \
		onResume();        \
	}

namespace kai
{
	class w_ModuleBase : public Base
	{
	public:
		w_ModuleBase();
		virtual ~w_ModuleBase() override;

		bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM);
		virtual bool start(void);
		virtual bool check(void);
		virtual void console(void *pConsole) override;

		virtual bool bRun(void);
		virtual bool bRunning(void);
		virtual bool bStopped(void);

		virtual void pause(void);
		virtual void resume(void);
		virtual void catchUp(void);
		virtual void stop(void);

	protected:
		virtual void onPause(void);
		virtual void onResume(void);

		virtual w_Thread *createThread(json *pJ, const string &name);
		virtual w_Thread *getThread(const string &name);

	private:
		virtual void update(void);

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_ModuleBase *>(pInstance))->update();
			return nullptr;
		}

	protected:
		w_Thread *m_pT = nullptr;
	};

}
#endif
