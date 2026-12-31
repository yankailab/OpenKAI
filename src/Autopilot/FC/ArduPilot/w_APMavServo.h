
#ifndef OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_SERVO_H
#define OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_SERVO_H

#include "w_APMavBase.h"

namespace kai
{

	struct AP_SERVO
	{
		string m_configKey;
		uint8_t m_iChan;
		uint16_t m_pwm;

		void init(void)
		{
			m_iChan = 9;
			m_pwm = 1500;
		}
	};

	class w_APMavServo : public w_ModuleBase
	{
	public:
		w_APMavServo();
		~w_APMavServo();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void);
		virtual bool check(void);
		virtual void update(void);
		virtual void console(void *pConsole);

	private:
		void updateServo(void);
		static void *getUpdate(void *pInstance)
		{
			((w_APMavServo *)pInstance)->update();
			return NULL;
		}

	protected:
		w_APMavBase *m_pAP = nullptr;
		vector<AP_SERVO> m_vServo;
	};

}

#endif
