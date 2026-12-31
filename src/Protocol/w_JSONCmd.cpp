// w_JSONCmd.cpp
// Created on: May 6, 2026
// Author: yankai

#include "w_JSONCmd.h"

namespace kai
{
	w_JSONCmd::w_JSONCmd()
	{
	}

	w_JSONCmd::~w_JSONCmd()
	{
		// Join before the derived vtable, dispatch targets and JSON state die.
		stop();
	}

	bool w_JSONCmd::loadConfig(void)
	{
		IF_F(!this->w_JSONBase::loadConfig());

		// jKv(j, "dirSave", m_dirSave);

		return true;
	}

	bool w_JSONCmd::saveConfig(bool bExport)
	{
		IF_F(!w_JSONBase::saveConfig(false));

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_JSONCmd::link(InstanceMgr *pM)
	{
		IF_F(!this->w_JSONBase::link(pM));
		const json &config = *m_pJ;

		vector<string> vB;
		jKv(config, "vBase", vB);
		m_vpB.clear();
		for (string n : vB)
		{
			Base *pB = static_cast<Base *>(pM->findModule(n));
			IF_CONT(!pB);

			m_vpB.push_back(pB);
		}

		return true;
	}

	bool w_JSONCmd::start(void)
	{
		NULL_F(m_pT);
		NULL_F(m_pTr);

		IF_F(!m_pT->startThread(getUpdate, this));
		if (!m_pTr->startThread(getUpdateR, this))
		{
			m_pT->join();
			return false;
		}

		return true;
	}

	void w_JSONCmd::stop(void)
	{
		// Stop remains valid after IO closes and before link()/start() succeeds.
		// Signal both workers before joining: the receiver can wake the sender.
		if (m_pT)
		{
			m_pT->stop();
		}
		if (m_pTr)
		{
			m_pTr->stop();
		}
		if (m_pTr)
		{
			m_pTr->join();
		}
		if (m_pT)
		{
			m_pT->join();
		}
	}

	bool w_JSONCmd::check(void)
	{
		return this->w_JSONBase::check();
	}

	void w_JSONCmd::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_JSONBase::console(pConsole);

		if (m_pTr)
		{
			m_pTr->console(pConsole);
		}
	}

	void w_JSONCmd::handleJson(const string &str)
	{
		json request;
		IF_(!str2JSON(str, request));

		string moduleName;
		IF_(!jKv(request, "module", moduleName));

		Base *pB = findModule(moduleName);
		NULL_(pB);

		pB->jsonCmd(request, static_cast<void *>(this));
	}

	void w_JSONCmd::send(void)
	{
		IF_(!check());

		const uint64_t nowNs = getTns();

		if (m_ieSendHB.update(nowNs))
		{
			sendHeartbeat();
		}
	}

	void w_JSONCmd::sendHeartbeat(void)
	{
		IF_(!check());

		json message = json::object();
		message["cmd"] = "hb";

		// bool r = sendJson(j);
		sendJson(message);
	}

	void w_JSONCmd::sendConfig(void)
	{
		IF_(!check());
	}

	void w_JSONCmd::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();
			if (!m_pT->bRun())
			{
				break;
			}

			send();
		}
	}

	void w_JSONCmd::updateR(void)
	{
		string strR = "";

		while (m_pTr->bRun())
		{
			m_pTr->autoFPS();
			if (!m_pTr->bRun())
			{
				break;
			}

			IF_CONT(!recvJson(&strR));

			m_pT->skipSleep();

			handleJson(strR);
			strR.clear();
		}
	}

	Base *w_JSONCmd::findModule(const string &name)
	{
		for (Base *pB : m_vpB)
		{
			IF_CONT(name != pB->getName());

			return pB;
		}

		return nullptr;
	}

}
