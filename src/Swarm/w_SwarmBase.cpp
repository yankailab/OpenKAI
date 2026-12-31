/*
 * w_SwarmBase.cpp
 *
 *  Created on: April 3, 2023
 *      Author: yankai
 */

#include "w_SwarmBase.h"

namespace kai
{

	w_SwarmBase::w_SwarmBase()
	{
	}

	w_SwarmBase::~w_SwarmBase()
	{
	}

	bool w_SwarmBase::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());

//		jKv(j, "tExpire", m_tExpire);

		return true;
	}

	bool w_SwarmBase::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_SwarmBase::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));

		return true;
	}

	bool w_SwarmBase::check(void)
	{
		return this->w_ModuleBase::check();
	}


	void w_SwarmBase::console(void *pConsole)
	{
		NULL_(pConsole);
		IF_(!check());
		this->w_ModuleBase::console(pConsole);
		
	}

}
