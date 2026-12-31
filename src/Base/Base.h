/*
 * Base.h
 *
 *  Created on: Sep 15, 2016
 *      Author: Kai Yan
 */

#ifndef OPENKAI_BASE_BASE_H
#define OPENKAI_BASE_BASE_H

#include "common.h"
#include "../Instance/JsonCfg.h"

using namespace std;

namespace kai
{
	class Base
	{
	public:
		Base();
		virtual ~Base();

		void setConfig(JsonCfg *pJcfg, json *pJ);
		void setName(const string &n);
		string getName(void);
		string getClass(void);

		virtual bool loadConfig(void);
		virtual bool saveConfig(bool bExport = false);

		virtual void console(void *pConsole);
		virtual void jsonCmd(const json &j, void *pJSONbase);

	protected:
		JsonCfg *m_pJcfg = nullptr;
		json *m_pJ = nullptr;

		string m_class = "";
		string m_name = "";

		bool m_bLog = false;
	};

}

#endif
