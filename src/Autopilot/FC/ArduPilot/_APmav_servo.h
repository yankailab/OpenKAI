
#ifndef OpenKAI_src_Autopilot_FC_ArduPilot__APmav_servo_H_
#define OpenKAI_src_Autopilot_FC_ArduPilot__APmav_servo_H_

#include "_APmav_base.h"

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

	class _APmav_servo : public w_ModuleBase
	{
	public:
		_APmav_servo();
		~_APmav_servo();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void);
		virtual bool check(void);
		virtual void update(void);
		virtual void console(void *pConsole);

	private:
		void updateServo(void);
		static void *getUpdate(void *This)
		{
			((_APmav_servo *)This)->update();
			return NULL;
		}

	protected:
		_APmav_base *m_pAP = nullptr;
		vector<AP_SERVO> m_vServo;
	};

}

#endif
