// Base.cpp
// Created on: Sep 15, 2016
// Author: Kai Yan

#include "Base.h"
#include "../UI/w_Console.h"

namespace kai
{

	Base::Base()
	{
	}

	Base::~Base()
	{
	}

	void Base::setConfig(JsonCfg *pJcfg, json *pJ)
	{
		NULL_(pJcfg);
		NULL_(pJ);

		m_pJcfg = pJcfg;
		m_pJ = pJ;
	}

	void Base::setName(const string &name)
	{
		m_name = name;
	}

	string Base::getName(void)
	{
		return m_name;
	}

	string Base::getClass(void)
	{
		return m_class;
	}

	bool Base::loadConfig(void)
	{
		NULL_F(m_pJcfg);
		if (!m_pJ)
		{
			m_pJ = jK(*m_pJcfg->getJson(), m_name);
		}
		IF_F(!m_pJ || !m_pJ->is_object());

		const json &config = *m_pJ;
		jKv(config, "name", m_name);
		jKv(config, "class", m_class);
		jKv(config, "bLog", m_bLog);

		IF_Le_F(m_name.empty(), "name empty");
		IF_Le_F(m_class.empty(), "class empty");

		return true;
	}

	bool Base::saveConfig(bool bExport)
	{
		IF_F(!m_pJcfg || !m_pJ || !m_pJ->is_object());

		// Update shared fields in place, preserving the rest of the document.
		(*m_pJ)["name"] = m_name;
		(*m_pJ)["class"] = m_class;
		(*m_pJ)["bLog"] = m_bLog;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	void Base::console(void *pConsole)
	{
		NULL_(pConsole);

		w_Console *pC = static_cast<w_Console *>(pConsole);
		pC->addMsg("____________________________________", COLOR_PAIR(kConsoleColName) | A_BOLD,
		           kConsoleXName, 1);
		pC->addMsg(this->getName(), COLOR_PAIR(kConsoleColName) | A_BOLD, kConsoleXName, 1);
	}

	void Base::jsonCmd(const json &request, void *pJSONBase)
	{
	}

}
