// Include the SDK before ncurses defines its timeout macro.
#include <xarm/wrapper/xarm_api.h>
#include "_xArm.h"

namespace kai
{

	_xArm::_xArm()
	{
	}

	_xArm::~_xArm()
	{
	}

	bool _xArm::loadConfig(void)
	{
		IF_F(!this->w_ActuatorBase::loadConfig());
		const json &j = *m_pJ;

		jKv(j, "ip", m_ip);
		jKv(j, "mode", m_mode);
		jKv(j, "state", m_state);

		m_pArm = new XArmAPI(m_ip, false, true);

		return true;
	}

	bool _xArm::saveConfig(bool bExport)
	{
		IF_F(!w_ActuatorBase::saveConfig(false));

		json &j = *m_pJ;
		j["ip"] = m_ip;
		j["mode"] = m_mode;
		j["state"] = m_state;

		IF__(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool _xArm::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool _xArm::check(void)
	{
		NULL_F(m_pArm);

		return this->w_ActuatorBase::check();
	}

	void _xArm::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			if (!m_bfStatus.b(actuator_powered))
			{
				if (!power(true))
				{
					m_pT->sleepT(NSEC_SEC);
					continue;
				}
			}

			readState();
		}
	}

	bool _xArm::power(bool bON)
	{
		IF_F(bON == m_bfStatus.b(actuator_powered));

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

	void _xArm::readState(void)
	{
		IF_(!check());

		fp32 pose[6];
		m_pArm->get_position(pose);

		fp32 angles[7];
		m_pArm->get_servo_angle(angles);
	}

}
