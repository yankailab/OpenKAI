#ifndef OPENKAI_AUTOPILOT_W_AUTOPILOT_BASE_H
#define OPENKAI_AUTOPILOT_W_AUTOPILOT_BASE_H

#include "../Universe/w_TransformRigid.h"
#include "../Protocol/w_JSONBase.h"
#include "../Utility/utilEvent.h"
#include "../Utility/utilVar.h"

#include <cstdint>

namespace kai
{
	enum AP_TYPE
	{
		ardupilot_unknown = 0,
		ardupilot_rover = 1,
		ardupilot_copter = 2,
		ardupilot_plane = 3,
		ardupilot_boat = 4,
	};

	enum AP_MODE
	{
		apMode_unknown = 0,
		apMode_manual = 1,
		apMode_fc = 2,
		apMode_ok = 3,
	};

	enum AP_ARM
	{
		apArm_unknown = 0,
		apArm_disarm = 1,
		apArm_arm = 2,
	};

	enum AP_GPS_FIX_TYPE
	{
		apGPS_unknown = 0,
	};

	class w_AutopilotBase : public w_ModuleBase
	{
	public:
		w_AutopilotBase();
		~w_AutopilotBase() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;
		virtual void console(void *pConsole) override;
		virtual void jsonCmd(const json &request, void *pJSONBase) override;

		// general
		virtual AP_TYPE getType(void);
		virtual bool setMode(AP_MODE mode);
		virtual bool setArm(AP_ARM arm);

		virtual AP_MODE getMode(void);
		virtual AP_ARM getArm(void);

		// status
		virtual float getRelativeAlt(void);
		virtual const Vector4d &getPosGlobal(void);
		virtual const Vector3f &getVelocity(void);
		virtual const Vector4d &getPosHome(void);

		virtual float getBattery(void);

	private:
		void updateAutopilot(void);
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_AutopilotBase *>(pInstance))->update();
			return nullptr;
		}

	protected:
		w_TransformRigid *m_pTf = nullptr;
		AP_TYPE m_type = ardupilot_unknown;

		// state control
		AP_MODE m_mode = apMode_unknown;
		AP_ARM m_arm = apArm_unknown;

		// read only
		float m_rAlt;
		Vector4d m_vPosGlobal = Vector4d::Zero(); // lat, lon, alt, hdg
		Vector3f m_vVelocity = Vector3f::Zero();
		Vector4d m_vPosHome = Vector4d::Zero(); // lat, lon, alt, hdg (optional)
		int8_t m_battery = -1; // remaining percentage in integer, -1:unknown

	};

}
#endif
