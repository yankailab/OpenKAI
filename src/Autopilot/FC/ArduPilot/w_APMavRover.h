#ifndef OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_ROVER_H
#define OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_ROVER_H

#include "w_APMavBase.h"

constexpr int kAPRoverCustomModes = 17;

namespace kai
{

	enum AP_ROVER_CUSTOM_MODE
	{
		AP_ROVER_MANUAL = 0,
		AP_ROVER_ACRO = 1,
		AP_ROVER_STEERING = 3,
		AP_ROVER_HOLD = 4,
		AP_ROVER_LOITER = 5,
		AP_ROVER_FOLLOW = 6,
		AP_ROVER_SIMPLE = 7,
		AP_ROVER_AUTO = 10,
		AP_ROVER_RTL = 11,
		AP_ROVER_SMART_RTL = 12,
		AP_ROVER_GUIDED = 15,
		AP_ROVER_INITIALISING = 16
	};

	const string kAPRoverCustomModeName[28] =
		{"MANUAL", "ACRO", "?", "STEERING", "HOLD", "LOITER", "FOLLOW", "SIMPLE", "?",
		 "?", "AUTO", "RTL", "SMART_RTL", "?", "?", "GUIDED", "INITIALISING"};


	class w_APMavRover : public w_APMavBase
	{
	public:
		w_APMavRover();
		~w_APMavRover();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void);
		virtual bool check(void);
		virtual void console(void *pConsole);
		virtual void jsonCmd(const json &j, void *pJSONbase);

		// copter specific
		virtual string getModeName(void);

	protected:
		virtual void updateApMavSend(void);
		virtual void updateApMavRecv(void);

	private:
		virtual void update(void);
		static void *getUpdate(void *pInstance)
		{
			((w_APMavRover *)pInstance)->update();
			return NULL;
		}

	protected:

	};

}
#endif
