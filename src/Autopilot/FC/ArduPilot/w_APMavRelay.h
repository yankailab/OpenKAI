
#ifndef OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_RELAY_H
#define OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_RELAY_H

#include "w_APMavBase.h"

namespace kai
{

	struct APRelay
	{
		string m_configKey;
		uint8_t m_iChan;
		bool m_bRelay;

		void init(void)
		{
			m_iChan = 9;
			m_bRelay = false;
		}
	};

	class w_APMavRelay : public w_ModuleBase
	{
	public:
		w_APMavRelay();
		~w_APMavRelay();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void);
		virtual bool check(void);
		virtual void update(void);
		virtual void console(void *pConsole);

	private:
		void updateRelay(void);
		static void *getUpdate(void *pInstance)
		{
			((w_APMavRelay *)pInstance)->update();
			return NULL;
		}

	protected:
		w_APMavBase *m_pAP = nullptr;
		vector<APRelay> m_vRelay;
	};

}

#endif
