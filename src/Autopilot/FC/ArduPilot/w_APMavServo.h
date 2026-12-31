
#ifndef OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_SERVO_H
#define OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_SERVO_H

#include "w_APMavBase.h"

#include <cstdint>
#include <string>
#include <vector>

namespace kai
{

	struct AP_SERVO
	{
		void init(void)
		{
			m_iChan = 9;
			m_pwm = 1500;
		}

		string m_configKey;
		uint8_t m_iChan;
		uint16_t m_pwm;
	};

	class w_APMavServo : public w_ModuleBase
	{
	public:
		w_APMavServo();
		~w_APMavServo() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;
		virtual void update(void) override;
		virtual void console(void *pConsole) override;

	private:
		void updateServo(void);

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_APMavServo *>(pInstance))->update();
			return nullptr;
		}

	protected:
		w_APMavBase *m_pAP = nullptr;
		vector<AP_SERVO> m_vServo;
	};

}

#endif
