// w_ActuatorBase.h
// Created on: May 16, 2019
// Author: yankai

#ifndef OPENKAI_ACTUATOR_W_ACTUATOR_BASE_H
#define OPENKAI_ACTUATOR_W_ACTUATOR_BASE_H

#include "../Universe/w_TransformRigid.h"
#include "../UI/w_Console.h"
#include "../Utility/BitFlag.h"

#include <array>
#include <mutex>
#include <algorithm>
#include <cfloat>
#include <cstdint>
#include <string>
#include <utility>

namespace kai
{

	enum ACTUATOR_BF_SET
	{
		actuator_power = 0, // set to energize
		actuator_setID = 1, // set to send set ID cmd
		actuator_setMode = 2, // set to send set mode cmd
		actuator_clearAlarm = 3, // set to clear alarm
		actuator_gotoOrigin = 4, // set to send goto origin command
		actuator_move = 5, // set to activate the move, unset to stop
		actuator_pos = 6, // set to send pos commands in update loop
		actuator_speed = 7,
		actuator_accel = 8,
		actuator_brake = 9,
	};

	enum ACTUATOR_BF_STATUS
	{
		actuator_powered = 0,  // set when energized
		actuator_alarm = 1, // set when there is an alarm
		actuator_ready = 2, // set when ready to move
		actuator_moving = 3,   // set during moving to target pos
		actuator_complete = 4, // achieved target pos within acceptable error range
	};

	struct ACTUATOR_V
	{
		float m_v;
		float m_vTarget;
		float m_vErr; // acceptable err range
		Vector2f m_vRange = Vector2f::Zero();

		void init(void)
		{
			m_v = 0.0;
			m_vTarget = 0.0;
			m_vErr = 0.0;
			m_vRange = Vector2f(-FLT_MAX, FLT_MAX);
		}

		bool bComplete(void)
		{
			return OPENKAI_EQUAL(m_v, m_vTarget, m_vErr);
		}

		void set(float v)
		{
			m_v = v;
		}

		float get(void)
		{
			return m_v;
		}

		void setTarget(float v)
		{
			m_vTarget = std::clamp(v, m_vRange.x(), m_vRange.y());
		}

		void setTargetNormalized(float v)
		{
			m_vTarget = m_vRange.x() + constrain<float>(v, 0, 1) * (m_vRange.y() - m_vRange.x());
		}

		void setTargetCurrent(void)
		{
			m_vTarget = m_v;
		}

		float getTarget(void)
		{
			return m_vTarget;
		}

		float getDtarget(void)
		{
			return m_vTarget - m_v;
		}

		Vector2f getRange(void)
		{
			return m_vRange;
		}

		void setErrRange(float v)
		{
			m_vErr = v;
		}

		float getErrRange(void)
		{
			return m_vErr;
		}
	};

	class w_ActuatorBase : public w_ModuleBase
	{
	public:
		w_ActuatorBase();
		~w_ActuatorBase() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual void console(void *pConsole) override;
		void jsonCmd(const json &j, void *pJSONBase) override;

		void power(bool bON);
		void move(bool bMove);
		void setMode(int mode);
		void gotoOrigin(void);
		void clearAlarm(void);

		int getID(void);
		bool bComplete(void);
		bool bAlarm(void);

		ACTUATOR_V *pos(void);
		ACTUATOR_V *speed(void);
		ACTUATOR_V *accel(void);
		ACTUATOR_V *brake(void);
		ACTUATOR_V *current(void);

	protected:
		std::array<std::pair<string, ACTUATOR_V *>, 5> actuatorValues(void);
		json actuatorConfig(void);
		string applyConfig(const json &config);
		string actuatorCommand(const string &cmd, const json &j);
		json actuatorReply(const json &j, const string &error);

		void setBitFlag(ACTUATOR_BF_SET bf);
		void setLastCmdTime(void);

		virtual bool bCmdTimeout(void);
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_ActuatorBase *>(pInstance))->update();
			return nullptr;
		}

	protected:
		std::mutex m_actuatorMutex;
		int m_id = 0;
		float m_origin = 0;
		int m_mode = 0;
		ACTUATOR_V m_p; // pos
		ACTUATOR_V m_s; // speed
		ACTUATOR_V m_a; // accel
		ACTUATOR_V m_b; // brake
		ACTUATOR_V m_c; // current

		uint64_t m_tLastCmdNs = 0;
		uint64_t m_tCmdTimeoutNs = kNsPerSec;
		INTERVAL_EVENT m_ieCheckAlarm;
		INTERVAL_EVENT m_ieReadStatus;
		INTERVAL_EVENT m_ieSendCMD;

		BIT_FLAG m_bfStatus;
		BIT_FLAG m_bfSet;

		w_ActuatorBase *m_pParent = nullptr;
		w_TransformRigid *m_pTf = nullptr;
	};

}
#endif
