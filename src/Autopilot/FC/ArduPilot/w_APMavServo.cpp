#include "w_APMavServo.h"

namespace kai
{

	w_APMavServo::w_APMavServo()
	{
	}

	w_APMavServo::~w_APMavServo()
	{
	}

	bool w_APMavServo::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		m_vServo.clear();
		const json *pJc = jK(config, "channels");
		OPENKAI_RETURN_IF(!pJc || !pJc->is_object(), true);
		const json &jc = *pJc;

		for (auto it = jc.begin(); it != jc.end(); it++)
		{
			const json &jEntry = it.value();
			IF_CONT(!jEntry.is_object());

			AP_SERVO servo;
			servo.m_configKey = it.key();
			servo.init();
			jKv(jEntry, "iChan", servo.m_iChan);
			jKv(jEntry, "pwm", servo.m_pwm);
			m_vServo.push_back(servo);
		}

		return true;
	}

	bool w_APMavServo::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		json &channels = config["channels"];
		if (!channels.is_object())
		{
			channels = json::object();
		}
		for (size_t servoIdx = 0; servoIdx < m_vServo.size(); ++servoIdx)
		{
			AP_SERVO &entry = m_vServo[servoIdx];
			if (entry.m_configKey.empty())
			{
				entry.m_configKey = std::to_string(servoIdx);
				while (channels.contains(entry.m_configKey))
				{
					entry.m_configKey += "_";
				}
			}
			json &value = channels[entry.m_configKey];
			if (!value.is_object())
			{
				value = json::object();
			}
			value["iChan"] = entry.m_iChan;
			value["pwm"] = entry.m_pwm;
		}

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_APMavServo::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));
		const json &config = *m_pJ;

		string instanceName = "";
		jKv(config, "w_APMavBase", instanceName);
		m_pAP = static_cast<w_APMavBase *>(pM->findModule(instanceName));
		NULL_F(m_pAP);

		return true;
	}

	bool w_APMavServo::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_APMavServo::check(void)
	{
		NULL_F(m_pAP);
		IF_F(!m_pAP->getMavlinkStream());

		return this->w_ModuleBase::check();
	}

	void w_APMavServo::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			updateServo();
		}
	}

	void w_APMavServo::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ModuleBase::console(pConsole);
		IF_(!check());

		for (AP_SERVO s : m_vServo)
		{
			(static_cast<w_Console *>(pConsole))
			    ->addMsg("Chan:" + i2str(static_cast<int>(s.m_iChan)) +
			                 ", pwm=" + i2str(static_cast<int>(s.m_pwm)),
			             1);
		}
	}

	void w_APMavServo::updateServo(void)
	{
		IF_(!check());

		d_MavlinkStream *pMavout = m_pAP->getMavlinkStream();

		for (AP_SERVO s : m_vServo)
		{
			pMavout->clDoSetServo(s.m_iChan, s.m_pwm);
		}
	}

}
