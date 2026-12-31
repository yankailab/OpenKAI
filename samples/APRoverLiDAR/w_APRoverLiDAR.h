#ifndef OPENKAI_SAMPLES_AP_ROVER_LI_DAR_W_AP_ROVER_LI_DAR_H
#define OPENKAI_SAMPLES_AP_ROVER_LI_DAR_W_AP_ROVER_LI_DAR_H

#include <mutex>
#include <OpenKAI/Protocol/w_JSONBase.h>
#include <OpenKAI/Navigation/w_GeoFence.h>
#include <OpenKAI/Universe/Grid/w_OctreeGridPCL.h>
#include <OpenKAI/Autopilot/FC/ArduPilot/w_APMavMove.h>
#include <OpenKAI/Autopilot/FC/ArduPilot/w_APMavRover.h>
#include <cstdint>

namespace kai
{
	enum AP_LIDAR_BTN
	{
		apLiDAR_btnNone = 0,
		apLiDAR_btnStop = 1,
		apLiDAR_btnLeft = 2,
		apLiDAR_btnRight = 3,
		apLiDAR_btnForward = 4,
		apLiDAR_btnBackward = 5,
	};

	enum AP_LIDAR_MODE
	{
		apLiDAR_modeStandby = 0,
		apLiDAR_modeManual = 1,
		apLiDAR_modeAuto = 2,
	};

	class w_APRoverLiDAR : public w_APMavMove
	{
	public:
		w_APRoverLiDAR();
		~w_APRoverLiDAR() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		void stop(void) override;
		virtual bool check(void) override;
		virtual void update(void) override;
		virtual void console(void *pConsole) override;
		virtual void jsonCmd(const json &request, void *pJSONBase) override;

		virtual void setSteerSpeed(float steer, float spd);

	protected:
		virtual void onPause(void) override;
		virtual void updateButton(void);
		virtual bool updateCtrl(void);
		virtual void updateDrive(void);
		bool getNavigation(Vector4d &position);
		void resetAvoidance(void);
		void stopControl(bool cutterOff);
		void updateAuto(float heading, const GeoFenceStatus &fence);

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_APRoverLiDAR *>(pInstance))->update();
			return nullptr;
		}

	protected:
		float m_steer = 0.0; // normalized, [-1, 1]
		float m_speed = 0.0; // normalized, [-1, 1]
		float m_pwmM = 1500;
		float m_pwmD = 500;
		uint8_t m_iRCSteer = 1;
		uint8_t m_iRCThrottle = 3;

		AP_LIDAR_BTN m_btnPressed = apLiDAR_btnNone;
		uint64_t m_tLastBtn = 0;
		// Button reset timeout in nanoseconds. The default is 100 ms.
		uint64_t m_tOutBtn = kNsPerSec / 10;

		AP_LIDAR_MODE m_dMode = apLiDAR_modeStandby;
		int m_apModeMove = AP_ROVER_MANUAL;
		w_GeoFence *m_pGfence = nullptr;
		w_OctreeGridPCL *m_pOctGrid = nullptr;
		float m_octGridOccu = 1;
		float m_speedGo = 0.2;
		float m_steerTurn = 0.2;
		float m_bumperTurnDeg = 60; // signed heading offset on bumper release; positive = right
		float m_hdgToleranceDeg = 5;
		uint64_t m_tOutNav = 2 * kNsPerSec;

		enum BUMPER_STATE
		{
			bumperClear, bumperReverse, bumperTurn
		};

		BUMPER_STATE m_bumperState = bumperClear;
		float m_bumperTargetHdg = 0;
		bool m_bFenceTurning = false;
		float m_fenceTurnDir = 1;
		bool m_bDirectControl = false;
		float m_directSteer = 0;
		float m_directSpeed = 0;
		// The JSON command handler and control worker share modes, commands and RC outputs.
		std::recursive_mutex m_ctrlMutex;

		bool m_bServoON = false;
		uint8_t m_iRCServo = 6;
		float m_pwmServoON = 2000;
		float m_pwmServoOFF = 1500;

		bool m_bEmergencyActiveLow = false; // BUTTON_CHANGE bit 0
		bool m_bBumperActiveLow = false; // BUTTON_CHANGE bit 1
		uint8_t m_buttonState = 0;
		uint64_t m_tButtonState = 0;
		bool m_bEmergencyBtn = false;
		bool m_bBumper = false;
	};

}
#endif
