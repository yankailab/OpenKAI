
#ifndef OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_RELAY_H
#define OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_RELAY_H

#include "w_APMavBase.h"

#include <cstdint>
#include <string>
#include <vector>

namespace kai
{

	struct APRelay
	{
		void init(void)
		{
			m_iChan = 9;
			m_bRelay = false;
		}

		string m_configKey;
		uint8_t m_iChan;
		bool m_bRelay;
	};

	class w_APMavRelay : public w_ModuleBase
	{
	public:
		w_APMavRelay();
		~w_APMavRelay() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;
		virtual void update(void) override;
		virtual void console(void *pConsole) override;

	private:
		void updateRelay(void);

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_APMavRelay *>(pInstance))->update();
			return nullptr;
		}

	protected:
		w_APMavBase *m_pAP = nullptr;
		vector<APRelay> m_vRelay;
	};

}

#endif
