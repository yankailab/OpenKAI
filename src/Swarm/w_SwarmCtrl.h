#ifndef OPENKAI_SWARM_W_SWARM_CTRL_H
#define OPENKAI_SWARM_W_SWARM_CTRL_H

#include "w_SwarmBase.h"

namespace kai
{

	class w_SwarmCtrl : public w_ModuleBase
	{
	public:
		w_SwarmCtrl();
		~w_SwarmCtrl();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void);
		virtual bool check(void);
		virtual void console(void *pConsole);

	private:
		virtual void update(void);
		static void *getUpdate(void *pInstance)
		{
			((w_SwarmCtrl *)pInstance)->update();
			return NULL;
		}

	protected:
	};

}
#endif
