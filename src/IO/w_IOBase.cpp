/*
 * w_IOBase.cpp
 *
 *  Created on: June 16, 2016
 *      Author: yankai
 */

#include "w_IOBase.h"

namespace kai
{

	w_IOBase::w_IOBase()
	{
	}

	w_IOBase::~w_IOBase()
	{
		stop();
		DEL(m_pTr);
	}

	bool w_IOBase::loadConfig(void)
	{
		stop();
		IF_F(!this->w_ModuleBase::loadConfig());
		json &j = *m_pJ;

		if (!j.contains("threadR"))
		{
			// Preserve the existing receive cadence until it is configured separately.
			j["threadR"] = {{"fps", m_pT->getTargetFPS()}};
		}
		
		DEL(m_pTr);
		m_pTr = createThread(jK(j, "threadR"), "threadR");
		return m_pTr != nullptr;
	}

	bool w_IOBase::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));
		IF_F(m_pTr && !m_pTr->saveConfig(false));

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_IOBase::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));
		const json &j = *m_pJ;

		string n = "";

		jKv(j, "d_BytePacketStreamIn", n);
		m_pBpStreamin = dynamic_cast<d_BytePacketStream *>(static_cast<d_DataObjBase *>(pM->findDataObject(n)));
		IF_Le_F(!n.empty() && !m_pBpStreamin, "d_BytePacketStreamIn not found: " + n);
		m_tLastBpStreamIn = 0;

		n.clear();
		jKv(j, "d_BytePacketStreamOut", n);
		m_pBpStreamout = dynamic_cast<d_BytePacketStream *>(static_cast<d_DataObjBase *>(pM->findDataObject(n)));
		IF_Le_F(!n.empty() && !m_pBpStreamout, "d_BytePacketStreamOut not found: " + n);

		return true;
	}

	bool w_IOBase::start(void)
	{
		if (!m_pT || !m_pTr || !bStopped())
		{
			return false;
		}
		if (!m_pT->startThread(getUpdateW, this) ||
			!m_pTr->startThread(getUpdateR, this))
		{
			stop();
			return false;
		}
		return true;
	}

	void w_IOBase::pause(void)
	{
		if (m_pT)
		{
			m_pT->pause();
		}
		if (m_pTr)
		{
			m_pTr->pause();
		}
	}

	void w_IOBase::resume(void)
	{
		if (m_pT)
		{
			m_pT->run();
		}
		if (m_pTr)
		{
			m_pTr->run();
		}
	}

	void w_IOBase::stop(void)
	{
		// Wake both workers before waiting for either to finish.
		if (m_pT)
		{
			m_pT->stop();
		}
		if (m_pTr)
		{
			m_pTr->stop();
		}
		if (m_pT)
		{
			m_pT->join();
		}
		if (m_pTr)
		{
			m_pTr->join();
		}
	}

	bool w_IOBase::bRun(void)
	{
		return (m_pT && m_pT->bRun()) || (m_pTr && m_pTr->bRun());
	}

	bool w_IOBase::bRunning(void)
	{
		return (m_pT && m_pT->bRunning()) || (m_pTr && m_pTr->bRunning());
	}

	bool w_IOBase::bStopped(void)
	{
		return (!m_pT || m_pT->bStopped()) && (!m_pTr || m_pTr->bStopped());
	}

	w_Thread *w_IOBase::getThread(const string &name)
	{
		if (m_pTr && m_pTr->getName() == name)
		{
			return m_pTr;
		}
		return w_ModuleBase::getThread(name);
	}

	void w_IOBase::updateW(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();
			if (!m_pT->bRun())
			{
				break;
			}

			// One worker owns reconnect attempts, including receive-only transports.
			if (!bOpen() && !open())
			{
				m_pT->sleepT(kNsPerSec);
				continue;
			}

			if (m_pBpStreamin)
			{
				writePackets();
			}
		}
	}

	void w_IOBase::writePackets(void)
	{
	}

	void w_IOBase::updateR(void)
	{
		while (m_pTr->bRun())
		{
			m_pTr->autoFPS();
			if (!m_pTr->bRun())
			{
				break;
			}

			if (bOpen() && m_pBpStreamout)
			{
				readPackets();
			}
		}
	}

	void w_IOBase::readPackets(void)
	{
	}

	bool w_IOBase::open(void)
	{
		return false;
	}

	bool w_IOBase::bOpen(void)
	{
		return (m_ioStatus == io_opened);
	}

	void w_IOBase::close(void)
	{
		m_ioStatus = io_closed;
	}

	IO_STATUS w_IOBase::getIOstatus(void)
	{
		return m_ioStatus.load();
	}

	void w_IOBase::setIOstatus(IO_STATUS s)
	{
		m_ioStatus = s;
	}

	void w_IOBase::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ModuleBase::console(pConsole);
		if (m_pTr)
		{
			m_pTr->console(pConsole);
		}
	}

}
