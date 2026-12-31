#ifndef OPENKAI_ACTUATOR_ARTICULATED_W_X_ARM_H
#define OPENKAI_ACTUATOR_ARTICULATED_W_X_ARM_H

#include "../w_ActuatorBase.h"

class XArmAPI;

namespace kai
{

	class w_XArm : public w_ActuatorBase
	{
	public:
		w_XArm();
		~w_XArm();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void);
		virtual bool check(void);

		virtual bool power(bool bON);

	protected:
		virtual void readState(void);

		virtual void update(void);
		static void *getUpdate(void *pInstance)
		{
			((w_XArm *)pInstance)->update();
			return NULL;
		}

	protected:
		XArmAPI *m_pArm = NULL;

		string m_ip = "192.168.1.222";
		int m_mode = 0;
		int m_state = 0;
	};

}
#endif
