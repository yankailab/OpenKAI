// Include the SDK before ncurses defines its timeout macro.
#include <xarm/wrapper/xarm_api.h>

#include "w_XArm.h"

namespace kai
{

	w_XArm::w_XArm()
	{
	}

	w_XArm::~w_XArm()
	{
	}

	bool w_XArm::loadConfig(void)
	{
		IF_F(!this->w_ActuatorBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "ip", m_ip);
		jKv(config, "mode", m_mode);
		jKv(config, "state", m_state);

		m_pArm = new XArmAPI(m_ip, false, true);

		return true;
	}

	bool w_XArm::saveConfig(bool bExport)
	{
		IF_F(!w_ActuatorBase::saveConfig(false));

		json &config = *m_pJ;
		config["ip"] = m_ip;
		config["mode"] = m_mode;
		config["state"] = m_state;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_XArm::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_XArm::check(void)
	{
		NULL_F(m_pArm);

		return this->w_ActuatorBase::check();
	}

	bool w_XArm::power(bool bON)
	{
		IF_F(bON == m_bfStatus.readBit(actuator_powered));

		if (bON)
		{
			m_pArm->connect();
			m_pArm->motion_enable(true);
			m_pArm->set_mode(0);
			m_pArm->set_state(0);
			m_bfStatus.set(actuator_powered);
		}
		else
		{
			m_bfStatus.clear(actuator_powered);
		}
		return true;
	}

	void w_XArm::readState(void)
	{
		IF_(!check());

		fp32 pose[6];
		m_pArm->get_position(pose);

		fp32 angles[7];
		m_pArm->get_servo_angle(angles);
	}

	void w_XArm::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			if (!m_bfStatus.readBit(actuator_powered))
			{
				if (!power(true))
				{
					m_pT->sleepT(kNsPerSec);
					continue;
				}
			}

			readState();
		}
	}

}
