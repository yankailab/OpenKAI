#ifndef OpenKAI_src_Swarm__SwarmCtrl_H_
#define OpenKAI_src_Swarm__SwarmCtrl_H_

#include "w_SwarmBase.h"

namespace kai
{

	class _SwarmCtrl : public w_ModuleBase
	{
	public:
		_SwarmCtrl();
		~_SwarmCtrl();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void);
		virtual bool check(void);
		virtual void console(void *pConsole);

	private:
		virtual void update(void);
		static void *getUpdate(void *This)
		{
			((_SwarmCtrl *)This)->update();
			return NULL;
		}

	protected:
	};

}
#endif
