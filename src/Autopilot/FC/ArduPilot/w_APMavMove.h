#ifndef OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_MOVE_H
#define OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_MOVE_H

#include "w_APMavBase.h"

#include <cstdint>

constexpr int kIgnoreYaw = (1 << 10);
constexpr int kIgnoreYawRate = (1 << 11);

constexpr int kAPMavRCChannels = 19;

namespace kai
{

	class w_APMavMove : public w_ModuleBase
	{
	public:
		w_APMavMove();
		~w_APMavMove() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual void update(void) override;
		virtual void console(void *pConsole) override;
		virtual bool check(void) override;

		virtual void setHold(void);

		virtual void setHdg(float yawAngle = 0,
		                    float yawRate = 0,
		                    bool bYaw = false,
		                    bool bYawRate = true,
		                    uint8_t frame = MAV_FRAME_BODY_OFFSET_NED);

		virtual void setVlocal(const Vector4f &vSpd,
		                       bool bYaw = false,
		                       bool bYawRate = true,
		                       uint8_t frame = MAV_FRAME_BODY_OFFSET_NED);

		virtual void setPlocal(const Vector4f &vP,
		                       bool bYaw = false,
		                       bool bYawRate = true,
		                       uint8_t frame = MAV_FRAME_BODY_OFFSET_NED);

		virtual void setPglobal(const Vector4d &vP,
		                        bool bYaw = true,
		                        bool bYawRate = false,
		                        uint8_t frame = MAV_FRAME_GLOBAL_RELATIVE_ALT_INT);

		virtual void doReposition(const Vector4d &vP, // Lat, Lon, Alt, Yaw
		                          float speed = -1,
		                          float radius = 0,
		                          uint8_t frame = MAV_FRAME_GLOBAL);

		// 1: default: relative
		virtual void setYawSpeed(float steer, float speed, float yawMode = 1.0);

		virtual void setRCChan(uint8_t iChan, uint16_t value, bool bSendCmd = false);
		virtual void releaseRCOverride(void);

	private:
		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_APMavMove *>(pInstance))->update();
			return nullptr;
		}

	protected:
		w_APMavBase *m_pAP = nullptr;

		mavlink_rc_channels_override_t m_rcOverride{};
		uint16_t *m_pRCChan[19] = {};
	};

}
#endif
