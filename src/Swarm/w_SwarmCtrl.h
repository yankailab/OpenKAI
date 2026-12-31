#ifndef OPENKAI_SWARM_W_SWARM_CTRL_H
#define OPENKAI_SWARM_W_SWARM_CTRL_H

#include "w_SwarmBase.h"

namespace kai
{

	class w_SwarmCtrl : public w_ModuleBase
	{
	public:
		w_SwarmCtrl();
		~w_SwarmCtrl() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;
		virtual void console(void *pConsole) override;

	private:
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_SwarmCtrl *>(pInstance))->update();
			return nullptr;
		}

	protected:
	};

}
#endif
