/*
 * w_Thread.h
 *
 *  Created on: Feb 3, 2021
 *      Author: yankai
 */

#ifndef OPENKAI_BASE_W_THREAD_H
#define OPENKAI_BASE_W_THREAD_H

#include "Base.h"
#include <atomic>

namespace kai
{
	enum THREAD_STATE
	{
		thread_stop = 0,
		thread_run = 1,
		thread_sleep = 2,
		thread_pause = 3
	};

	class w_Thread : public Base
	{
	public:
		w_Thread();
		virtual ~w_Thread() override;

		bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool startThread(void *(*startRoutine)(void *), void *__restrict arg);
		virtual void console(void *pConsole) override;

		bool bStopped(void);
		bool bRunning(void);
		bool bPaused(void);

		bool bRun(void);
		void run(void);
		void pause(void);
		void stop(void);
		void join(void); // request stop and wait without cancelling the worker

		bool bOnPause(void);
		bool bOnResume(void);

		void sleepT(int64_t nsec);
		void skipSleep(void);
		void updateCounter(void);	// increment update counter to skip sleep if not catched up with new dependent data
		void autoFPS(void);

		uint64_t getFPS(void);
		void setTargetFPS(int fps);
		uint64_t getTargetFPS(void);
		uint64_t getDtNs(void);
		uint64_t getTfromNs(void);
		uint64_t getTtoNs(void);

	protected:
		pthread_t m_threadID = 0;
		pthread_mutex_t m_wakeupMutex;
		pthread_cond_t m_wakeupSignal;

		std::atomic<THREAD_STATE> m_setState{thread_stop};
		std::atomic<THREAD_STATE> m_state{thread_stop};

		uint64_t m_tFromNs = 0;
		uint64_t m_tToNs = 0;
		uint64_t m_targetFPS = kDefaultFPS;
		uint64_t m_targetTns = kNsPerSec / m_targetFPS;
		uint64_t m_dTns = 1;
		uint64_t m_fps = 0;
		bool m_bSkipSleep = false;

		uint64_t m_iUpdate = 0;	// update counter, incremented when dependent data is updated
		uint64_t m_iCatchUp = 0;// catch up counter, if iCatchUp < iUpdate, skipSleep
	};

}
#endif
