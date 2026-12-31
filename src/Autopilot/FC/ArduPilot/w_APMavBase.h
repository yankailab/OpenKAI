#ifndef OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_BASE_H
#define OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_BASE_H

#include "../../../DataObject/d_MavlinkStream.h"
#include "../../w_AutopilotBase.h"

#include <cstdint>

namespace kai
{
	struct AP_MOUNT
	{
		void init(void)
		{
			m_bEnable = false;
			m_control.input_a = 0; // pitch
			m_control.input_b = 0; // roll
			m_control.input_c = 0; // yaw
			m_control.save_position = 0;
			m_config.stab_pitch = 0;
			m_config.stab_roll = 0;
			m_config.stab_yaw = 0;
			m_config.mount_mode = 2;
		}

		bool m_bEnable;
		mavlink_mount_control_t m_control;
		mavlink_mount_configure_t m_config;
	};

	class w_APMavBase : public w_AutopilotBase
	{
	public:
		w_APMavBase();
		~w_APMavBase() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;
		virtual void console(void *pConsole) override;
		virtual void jsonCmd(const json &request, void *pJSONBase) override;

		virtual AP_MODE getMode(void) override;
		virtual AP_ARM getArm(void) override;

		virtual void setCustomMode(int32_t mode);
		virtual int32_t getCustomMode(void);

		// Mavlink
		virtual d_MavlinkStream *getMavlinkStream(void);
		virtual int getMyType(void);
		virtual uint8_t getMySysID(void);
		virtual uint8_t getMyComID(void);
		virtual uint8_t getTargetSysID(void);
		virtual uint8_t getTargetComID(void);

		// gimbal, payloads
		virtual void setMount(AP_MOUNT &mount);

		// status
		int getGPSFixType(void);
		int getGPSHAcc(void);

	protected:
		// update loop
		virtual void updateApMavSend(void);
		virtual void updateApMavRecv(void);

	private:
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_APMavBase *>(pInstance))->update();
			return nullptr;
		}

	protected:
		d_MavlinkStream *m_pMavStreamin = nullptr;

		int m_myType = MAV_TYPE_GCS;
		uint8_t m_mySysID = 255;
		uint8_t m_myComID = MAV_COMP_ID_MISSIONPLANNER;
		uint8_t m_targetSysID = 0;
		uint8_t m_targetComID = 0;

		INTERVAL_EVENT m_ieSendHB;
		INTERVAL_EVENT m_ieSendMsgInt;

		// status received from FC
		AP_MODE m_modeFC = apMode_unknown;
		AP_ARM m_armFC = apArm_unknown;

		int32_t m_customMode = -1;
		int32_t m_customModeFC = -1;

		int8_t m_gpsFixType = -1;
		int m_gpsHacc = INT32_MAX;
	};

}
#endif
