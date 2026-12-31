#ifndef OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_RC_CHANNEL_H
#define OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_RC_CHANNEL_H

#include "w_APMavBase.h"
#include "../../../Utility/RC.h"

namespace kai
{

	class w_APMavRcChannel : public w_ModuleBase
	{
	public:
		w_APMavRcChannel();
		~w_APMavRcChannel() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;
		virtual void update(void) override;
		virtual void console(void *pConsole) override;

	private:
		void updateRCChannel(void);

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_APMavRcChannel *>(pInstance))->update();
			return nullptr;
		}

	protected:
		w_APMavBase *m_pAP = nullptr;
		RC_CHANNEL m_rcMode;
		RC_CHANNEL m_rcStickV;
		RC_CHANNEL m_rcStickH;
	};

}

#endif
