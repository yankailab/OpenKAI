#ifndef OPENKAI_ACTUATOR_ARTICULATED_W_X_ARM_H
#define OPENKAI_ACTUATOR_ARTICULATED_W_X_ARM_H

#include "../w_ActuatorBase.h"

#include <string>

class XArmAPI;

namespace kai
{

	class w_XArm : public w_ActuatorBase
	{
	public:
		w_XArm();
		~w_XArm() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void) override;
		virtual bool check(void) override;

		virtual bool power(bool bON);

	protected:
		virtual void readState(void);

		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_XArm *>(pInstance))->update();
			return nullptr;
		}

	protected:
		XArmAPI *m_pArm = nullptr;

		string m_ip = "192.168.1.222";
		int m_mode = 0;
		int m_state = 0;
	};

}
#endif
