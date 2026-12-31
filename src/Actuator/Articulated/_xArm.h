#ifndef OpenKAI_src_Actuator_Articulated__xArm_H_
#define OpenKAI_src_Actuator_Articulated__xArm_H_

#include "../w_ActuatorBase.h"

class XArmAPI;

namespace kai
{

	class _xArm : public w_ActuatorBase
	{
	public:
		_xArm();
		~_xArm();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void);
		virtual bool check(void);

		virtual bool power(bool bON);

	protected:
		virtual void readState(void);

		virtual void update(void);
		static void *getUpdate(void *This)
		{
			((_xArm *)This)->update();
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
