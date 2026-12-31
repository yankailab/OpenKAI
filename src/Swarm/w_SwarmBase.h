/*
 * w_SwarmBase.h
 *
 *  Created on: April 3, 2023
 *      Author: yankai
 */

#ifndef OPENKAI_SWARM_W_SWARM_BASE_H
#define OPENKAI_SWARM_W_SWARM_BASE_H

#include "../Base/w_ModuleBase.h"

namespace kai
{

	class w_SwarmBase : public w_ModuleBase
	{
	public:
		w_SwarmBase();
		virtual ~w_SwarmBase() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool check(void) override;
		virtual void console(void *pConsole) override;


	protected:
	};

}
#endif
