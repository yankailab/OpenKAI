// ThreadBase.cpp
// Created on: Feb 3, 2021
// Author: yankai

#include "w_Thread.h"
#include "../UI/w_Console.h"

namespace kai
{
	static int initMonotonicCond(pthread_cond_t *pCond)
	{
		pthread_condattr_t attr;

		int result = pthread_condattr_init(&attr);
		if (result != 0)
		{
			return result;
		}

		result = pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
		if (result == 0)
		{
			result = pthread_cond_init(pCond, &attr);
		}

		pthread_condattr_destroy(&attr);
		return result;
	}

	w_Thread::w_Thread()
	{
		m_class = "w_Thread";

		pthread_mutex_init(&m_wakeupMutex, nullptr);

		initMonotonicCond(&m_wakeupSignal);
	}

	w_Thread::~w_Thread()
	{
		if (m_threadID != 0)
		{
			stop();
			pthread_cancel(m_threadID);
			pthread_join(m_threadID, nullptr);
			m_threadID = 0;
		}

		pthread_mutex_destroy(&m_wakeupMutex);
		pthread_cond_destroy(&m_wakeupSignal);
	}

	bool w_Thread::loadConfig(void)
	{
		IF_F(!this->Base::loadConfig());
		json &config = *m_pJ;

		float fps = kDefaultFPS;
		jKv(config, "fps", fps);
		setTargetFPS(fps);

		return true;
	}

	bool w_Thread::saveConfig(bool bExport)
	{
		IF_F(!Base::saveConfig(false));

		(*m_pJ)["fps"] = m_targetFPS;
		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_Thread::startThread(void *(*startRoutine)(void *),
	                           void *__restrict arg)
	{
		IF_F(m_threadID != 0);

		m_setState = thread_run;
		m_tFromNs = getTns();

		const int result = pthread_create(&m_threadID, 0, startRoutine, arg);
		IF_F(result != 0);

		m_state = thread_run;
		return true;
	}

	void w_Thread::console(void *pConsole)
	{
		NULL_(pConsole);

		string msg = "FPS: " + i2str(m_fps);
		string title = " " + this->getName();

		w_Console *pC = static_cast<w_Console *>(pConsole);
		pC->addMsg(title, COLOR_PAIR(kConsoleColName) | A_BOLD, kConsoleXName, 1);
		pC->addMsg(msg, COLOR_PAIR(kConsoleColFPS) | A_BOLD, kConsoleXFPS);
	}

	bool w_Thread::bStopped(void)
	{
		return (m_state == thread_stop);
	}

	bool w_Thread::bRunning(void)
	{
		return (m_state == thread_run);
	}

	bool w_Thread::bPaused(void)
	{
		return (m_state == thread_pause);
	}

	bool w_Thread::bRun(void)
	{
		return (m_setState != thread_stop);
	}

	void w_Thread::run(void)
	{
		m_setState = thread_run;
		pthread_cond_signal(&m_wakeupSignal);
	}

	void w_Thread::pause(void)
	{
		m_setState = thread_pause;
	}

	void w_Thread::stop(void)
	{
		pthread_mutex_lock(&m_wakeupMutex);
		m_setState = thread_stop;
		pthread_cond_signal(&m_wakeupSignal);
		pthread_mutex_unlock(&m_wakeupMutex);
	}

	void w_Thread::join(void)
	{
		stop();
		if (m_threadID != 0 && !pthread_equal(m_threadID, pthread_self()))
		{
			pthread_join(m_threadID, nullptr);
			m_threadID = 0;
			m_state = thread_stop;
		}
	}

	bool w_Thread::bOnPause(void)
	{
		IF_F(m_setState != thread_pause);
		IF_F(m_state == thread_pause);

		m_state = thread_pause;
		return true;
	}

	bool w_Thread::bOnResume(void)
	{
		IF_F(m_state != thread_pause);
		m_state = thread_run;

		return true;
	}

	void w_Thread::sleepT(int64_t nsec)
	{
		m_state = thread_sleep;

		if (nsec > 0)
		{
			struct timespec ts;
			clock_gettime(CLOCK_MONOTONIC, &ts);

			const uint64_t dS = nsec / kNsPerSec;
			ts.tv_sec += dS;
			ts.tv_nsec += nsec - (dS * kNsPerSec);

			while (ts.tv_nsec >= kNsPerSec)
			{
				ts.tv_sec++;
				ts.tv_nsec -= kNsPerSec;
			}

			pthread_mutex_lock(&m_wakeupMutex);
			if (m_setState != thread_stop)
			{
				pthread_cond_timedwait(&m_wakeupSignal, &m_wakeupMutex, &ts);
			}
			pthread_mutex_unlock(&m_wakeupMutex);
		}
		else
		{
			pthread_mutex_lock(&m_wakeupMutex);
			if (m_setState != thread_stop)
			{
				pthread_cond_wait(&m_wakeupSignal, &m_wakeupMutex);
			}
			pthread_mutex_unlock(&m_wakeupMutex);
		}

		m_state = thread_run;
	}

	void w_Thread::skipSleep(void)
	{
		m_bSkipSleep = true;
	}

	void w_Thread::updateCounter(void)
	{
		m_iUpdate++;
	}

	void w_Thread::autoFPS(void)
	{
		m_tToNs = getTns();

		if (m_iUpdate > 0) // update counter enabled
		{
			if (m_iCatchUp < m_iUpdate) // outdated, catch it up
			{
				m_iCatchUp = m_iUpdate;
				skipSleep();
			}
		}

		if (m_bSkipSleep)
		{
			m_bSkipSleep = false;
		}
		else
		{
			const uint64_t elapsedNs = m_tToNs - m_tFromNs;
			if (elapsedNs < m_targetTns)
			{
				const uint64_t sleepNs = m_targetTns - elapsedNs;
				if (sleepNs > kNsPerMs)
				{
					sleepT(sleepNs);
				}
			}
		}

		if (m_setState == thread_pause)
		{
			m_fps = 0;
			sleepT(0);
			m_tFromNs = getTns();
		}

		const uint64_t tNow = getTns();
		m_dTns = tNow - m_tFromNs + 1;
		m_tFromNs = tNow;
		m_fps = kNsPerSec / m_dTns;
	}

	uint64_t w_Thread::getFPS(void)
	{
		return m_fps;
	}

	void w_Thread::setTargetFPS(int fps)
	{
		IF_(fps <= 0);

		m_targetFPS = fps;
		m_targetTns = kNsPerSec / m_targetFPS;
	}

	uint64_t w_Thread::getTargetFPS(void)
	{
		return m_targetFPS;
	}

	uint64_t w_Thread::getDtNs(void)
	{
		return m_dTns;
	}

	uint64_t w_Thread::getTfromNs(void)
	{
		return m_tFromNs;
	}

	uint64_t w_Thread::getTtoNs(void)
	{
		return m_tToNs;
	}
}
