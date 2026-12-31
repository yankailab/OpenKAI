// w_Console.cpp
// Created on: Oct 13, 2019
// Author: Kai Yan

#include "w_Console.h"

namespace kai
{

	w_Console::w_Console()
	{
	}

	w_Console::~w_Console()
	{
		stop();
	}

	bool w_Console::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());

		IF_F(initscr() == nullptr);
		m_bInitialized = true;
		noecho();
		cbreak();
		start_color();
		use_default_colors();
		init_pair(kConsoleColTitle, COLOR_WHITE, -1);
		init_pair(kConsoleColName, COLOR_GREEN, -1);
		init_pair(kConsoleColFPS, COLOR_YELLOW, -1);
		init_pair(kConsoleColMsg, COLOR_WHITE, -1);
		init_pair(kConsoleColError, COLOR_RED, -1);

		return true;
	}

	bool w_Console::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_Console::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));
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

	bool w_Console::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_Console::stop(void)
	{
		// A final refresh after endwin() would put the terminal back into curses mode.
		if (m_pT)
		{
			m_pT->join();
		}

		if (m_bInitialized && !isendwin())
		{
			endwin();
		}
	}

	void w_Console::addMsg(const string &msg, int iLine)
	{
		addMsg(msg, COLOR_PAIR(kConsoleColMsg), kConsoleXMsg, iLine);
	}

	void w_Console::addMsg(const string &msg, int iCol, int iX, int iLine)
	{
		attrset(iCol);
		m_iY += iLine;
		mvaddstr(m_iY, iX, msg.c_str());
	}

	void w_Console::updateConsole(void)
	{
		move(0, 0);
		refresh();
		erase();

		attrset(COLOR_PAIR(kConsoleColTitle) | A_BOLD);
		mvaddstr(0, 1, this->getName().c_str());
		m_iY = 0;

		for (Base *pB : m_vpB)
		{
			pB->console(this);
		}
	}

	void w_Console::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			updateConsole();
		}
	}

}
