// Created on: May 16, 2019
// Author: yankai
#include "w_ActuatorBase.h"
#ifdef WITH_PROTOCOL
#include "../Protocol/w_JSONBase.h"
#endif

namespace kai
{

	static bool validFloat(const json &value)
	{
		return value.is_number() && std::isfinite(value.get<float>());
	}

	w_ActuatorBase::w_ActuatorBase()
	{
		m_p.init();
		m_s.init();
		m_a.init();
		m_b.init();
		m_c.init();

		m_ieCheckAlarm.init(kNsPerSec);
		m_ieReadStatus.init(kNsPerSec / 10);
		m_ieSendCMD.init(kNsPerSec / 50);

		m_bfStatus.clearAll();
		m_bfSet.clearAll();
	}

	w_ActuatorBase::~w_ActuatorBase()
	{
	}

	bool w_ActuatorBase::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &j = *m_pJ;

		jKv(j, "id", m_id);
		jKv(j, "mode", m_mode);

		jKv(j, "pOrigin", m_origin);
		jKv(j, "p", m_p.m_v);
		jKv(j, "pTarget", m_p.m_vTarget);
		jKv(j, "pErr", m_p.m_vErr);
		jKv<float>(j, "pRange", m_p.m_vRange);

		jKv(j, "s", m_s.m_v);
		jKv(j, "sTarget", m_s.m_vTarget);
		jKv(j, "sErr", m_s.m_vErr);
		jKv<float>(j, "sRange", m_s.m_vRange);

		jKv(j, "a", m_a.m_v);
		jKv(j, "aTarget", m_a.m_vTarget);
		jKv(j, "aErr", m_a.m_vErr);
		jKv<float>(j, "aRange", m_a.m_vRange);

		jKv(j, "b", m_b.m_v);
		jKv(j, "bTarget", m_b.m_vTarget);
		jKv(j, "bErr", m_b.m_vErr);
		jKv<float>(j, "bRange", m_b.m_vRange);

		jKv(j, "c", m_c.m_v);
		jKv(j, "cTarget", m_c.m_vTarget);
		jKv(j, "cErr", m_c.m_vErr);
		jKv<float>(j, "cRange", m_c.m_vRange);

		jKv(j, "tCmdTimeoutNs", m_tCmdTimeoutNs);
		jKv(j, "tIntCheckAlarm", m_ieCheckAlarm.m_tInterval);
		jKv(j, "tIntReadStatus", m_ieReadStatus.m_tInterval);
		jKv(j, "tIntSendCMD", m_ieSendCMD.m_tInterval);

		bool bf;

		bf = 0;
		jKv(j, "bfSetPower", bf);
		if (bf)
		{
			m_bfSet.set(actuator_power);
		}

		bf = 0;
		jKv(j, "bfSetID", bf);
		if (bf)
		{
			m_bfSet.set(actuator_setID);
		}

		bf = 0;
		jKv(j, "bfSetMode", bf);
		if (bf)
		{
			m_bfSet.set(actuator_setMode);
		}

		bf = 0;
		jKv(j, "bfGotoOrigin", bf);
		if (bf)
		{
			m_bfSet.set(actuator_gotoOrigin);
		}

		bf = 0;
		jKv(j, "bfClearAlarm", bf);
		if (bf)
		{
			m_bfSet.set(actuator_clearAlarm);
		}

		bf = 0;
		jKv(j, "bfMove", bf);
		if (bf)
		{
			m_bfSet.set(actuator_move);
		}

		return true;
	}

	bool w_ActuatorBase::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &j = *m_pJ;
		j.update(actuatorConfig());
		for (const auto &[key, pValue] : actuatorValues())
		{
			j[key] = pValue->get();
		}
		j["bfSetPower"] = m_bfSet.b(actuator_power);
		j["bfSetID"] = m_bfSet.b(actuator_setID);
		j["bfSetMode"] = m_bfSet.b(actuator_setMode);
		j["bfGotoOrigin"] = m_bfSet.b(actuator_gotoOrigin);
		j["bfClearAlarm"] = m_bfSet.b(actuator_clearAlarm);
		j["bfMove"] = m_bfSet.b(actuator_move);

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_ActuatorBase::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));
		const json &j = *m_pJ;

		string n = "";
		jKv(j, "w_ActuatorBase", n);
		m_pParent = static_cast<w_ActuatorBase *>(pM->findModule(n));

		n = "";
		jKv(*m_pJ, "w_TransformRigid", n);
		m_pTf = dynamic_cast<w_TransformRigid *>(static_cast<w_ModuleBase *>(pM->findModule(n)));

		return true;
	}

	bool w_ActuatorBase::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_ActuatorBase::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ModuleBase::console(pConsole);

		w_Console *pC = static_cast<w_Console *>(pConsole);
		const int nD = 5;

		pC->addMsg("ID: " + i2str(m_id), 1);

		ACTUATOR_V *pV;

		pV = pos();
		pC->addMsg("p=" + f2str(pV->m_v) +
					   ", pT=" + f2str(pV->m_vTarget) +
					   ", pRange=[" +
		               f2str(pV->m_vRange.x(), nD) + ", " + f2str(pV->m_vRange.y(), nD) + "]" +
		               ", pOrigin=" + f2str(m_origin) +
					   ", pE=" + f2str(pV->m_vErr),
		           1);

		pV = speed();
		pC->addMsg("s=" + f2str(pV->m_v) +
					   ", sT=" + f2str(pV->m_vTarget) +
					   ", sRange=[" +
		               f2str(pV->m_vRange.x(), nD) + ", " + f2str(pV->m_vRange.y(), nD) + "]" +
		               ", sE=" + f2str(pV->m_vErr),
		           1);

		pV = accel();
		pC->addMsg("a=" + f2str(pV->m_v) +
					   ", aT=" + f2str(pV->m_vTarget) +
					   ", aRange=[" +
		               f2str(pV->m_vRange.x(), nD) + ", " + f2str(pV->m_vRange.y(), nD) + "]" +
		               ", aE=" + f2str(pV->m_vErr),
		           1);

		pV = brake();
		pC->addMsg("b=" + f2str(pV->m_v) +
					   ", bT=" + f2str(pV->m_vTarget) +
					   ", bRange=[" +
		               f2str(pV->m_vRange.x(), nD) + ", " + f2str(pV->m_vRange.y(), nD) + "]" +
		               ", bE=" + f2str(pV->m_vErr),
		           1);

		pV = current();
		pC->addMsg("c=" + f2str(pV->m_v) +
					   ", cT=" + f2str(pV->m_vTarget) +
					   ", cRange=[" +
		               f2str(pV->m_vRange.x(), nD) + ", " + f2str(pV->m_vRange.y(), nD) + "]" +
		               ", cE=" + f2str(pV->m_vErr),
		           1);
	}

	void w_ActuatorBase::jsonCmd(const json &j, void *pJSONBase)
	{
#ifdef WITH_PROTOCOL
		string cmd;
		if (!pJSONBase || !jKv(j, "cmd", cmd))
		{
			return;
		}
		json reply;
		{
			std::lock_guard lock(m_actuatorMutex);
			reply = actuatorReply(j, actuatorCommand(cmd, j));
		}
		static_cast<w_JSONBase *>(pJSONBase)->sendJson(reply);
#endif
	}

	void w_ActuatorBase::power(bool bON)
	{
		if (bON)
		{
			m_bfSet.set(actuator_power);
		}
		else
		{
			m_bfSet.clear(actuator_power);
		}
	}

	void w_ActuatorBase::move(bool bMove)
	{
		if (bMove)
		{
			setLastCmdTime();
			m_bfSet.set(actuator_move);
		}
		else
		{
			m_bfSet.clear(actuator_move);
			m_bfSet.clear(actuator_gotoOrigin);
		}
	}

	void w_ActuatorBase::setMode(int mode)
	{
		m_mode = mode;
		m_bfSet.set(actuator_setMode);
	}

	void w_ActuatorBase::gotoOrigin(void)
	{
		m_p.setTarget(m_origin);
		m_bfSet.set(actuator_gotoOrigin);
	}

	void w_ActuatorBase::clearAlarm(void)
	{
		m_bfSet.set(actuator_clearAlarm);
	}

	int w_ActuatorBase::getID(void)
	{
		return m_id;
	}

	bool w_ActuatorBase::bComplete(void)
	{
		IF_F(!m_p.bComplete());

		return true;
	}

	bool w_ActuatorBase::bAlarm(void)
	{
		return m_bfStatus.b(actuator_alarm);
	}

	ACTUATOR_V *w_ActuatorBase::pos(void)
	{
		return &m_p;
	}

	ACTUATOR_V *w_ActuatorBase::speed(void)
	{
		return &m_s;
	}

	ACTUATOR_V *w_ActuatorBase::accel(void)
	{
		return &m_a;
	}

	ACTUATOR_V *w_ActuatorBase::brake(void)
	{
		return &m_b;
	}

	ACTUATOR_V *w_ActuatorBase::current(void)
	{
		return &m_c;
	}

	std::array<std::pair<string, ACTUATOR_V *>, 5> w_ActuatorBase::actuatorValues(void)
	{
		return {{{"p", &m_p}, {"s", &m_s}, {"a", &m_a}, {"b", &m_b}, {"c", &m_c}}};
	}

	json w_ActuatorBase::actuatorConfig(void)
	{
		json config = {{"id", m_id},
		               {"mode", m_mode},
		               {"pOrigin", m_origin},
		               {"tCmdTimeoutNs", m_tCmdTimeoutNs},
		               {"tIntCheckAlarm", m_ieCheckAlarm.m_tInterval},
		               {"tIntReadStatus", m_ieReadStatus.m_tInterval},
		               {"tIntSendCMD", m_ieSendCMD.m_tInterval}};
		for (const auto &[key, pValue] : actuatorValues())
		{
			config[key + "Target"] = pValue->m_vTarget;
			config[key + "Err"] = pValue->m_vErr;
			config[key + "Range"] = {pValue->m_vRange.x(), pValue->m_vRange.y()};
		}
		return config;
	}

	string w_ActuatorBase::applyConfig(const json &config)
	{
		if (!config.is_object() || config.empty())
		{
			return "Expected a nonempty config object";
		}

		// Validate the entire patch before committing any changes to a running actuator.
		json next = actuatorConfig();
		for (const auto &[key, value] : config.items())
		{
			if (!next.contains(key) || key == "id" || key == "mode")
			{
				return "Unknown or read-only parameter: " + key;
			}
			if (next[key].is_array())
			{
				if (!value.is_array() || value.size() != 2 || !validFloat(value[0]) ||
				    !validFloat(value[1]) || value[0] > value[1])
				{
					return "Invalid range: " + key;
				}
			}
			else if (key[0] == 't')
			{
				if (!value.is_number_integer() || value < 0)
				{
					return "Expected a nonnegative interval in ns: " + key;
				}
			}
			else if (!validFloat(value))
			{
				return "Expected a finite number: " + key;
			}
			next[key] = value;
		}

		for (const auto &[key, pValue] : actuatorValues())
		{
			const json &range = next[key + "Range"];
			const json &target = next[key + "Target"];
			if (next[key + "Err"] < 0 || target < range[0] || target > range[1])
			{
				return "Check " + key + "Target, range and tolerance";
			}
		}

		m_origin = next["pOrigin"];
		for (const auto &[key, pValue] : actuatorValues())
		{
			const json &range = next[key + "Range"];
			pValue->m_vRange = Vector2f(range[0].get<float>(), range[1].get<float>());
			pValue->setTarget(next[key + "Target"]);
			pValue->setErrRange(next[key + "Err"]);
		}
		m_tCmdTimeoutNs = next["tCmdTimeoutNs"];
		m_ieCheckAlarm.m_tInterval = next["tIntCheckAlarm"];
		m_ieReadStatus.m_tInterval = next["tIntReadStatus"];
		m_ieSendCMD.m_tInterval = next["tIntSendCMD"];
		return "";
	}

	string w_ActuatorBase::actuatorCommand(const string &cmd, const json &j)
	{
		if (cmd == "getConfig" || cmd == "getStatus")
		{
			return "";
		}
		if (cmd == "setConfig")
		{
			return applyConfig(j.value("config", json()));
		}
		if (cmd == "saveConfig")
		{
			if (m_bfSet.b(actuator_move) || m_bfSet.b(actuator_power))
			{
				return "Disable output before saving";
			}
			return saveConfig(true) ? "" : "Could not save the launch configuration";
		}
		if (cmd == "setMode" || cmd == "setID")
		{
			const string key = cmd == "setMode" ? "mode" : "id";
			const json *pValue = jK(j, key);
			if (!pValue || !pValue->is_number_integer() || *pValue < 0 || *pValue > INT_MAX)
			{
				return "Invalid " + key;
			}
			if (cmd == "setMode")
			{
				setMode(pValue->get<int>());
			}
			else
			{
				m_id = pValue->get<int>();
				setBitFlag(actuator_setID);
			}
			return "";
		}
		if (cmd == "power" || cmd == "move")
		{
			bool on = false;
			if (!jKv(j, "on", on))
			{
				return "Expected a boolean on field";
			}
			if (cmd == "power")
			{
				power(on);
			}
			if (cmd == "move" || !on)
			{
				move(on);
			}
			return "";
		}
		if (cmd == "stop")
		{
			move(false);
		}
		else if (cmd == "gotoOrigin")
		{
			gotoOrigin();
		}
		else if (cmd == "clearAlarm")
		{
			clearAlarm();
		}
		else
		{
			return "Unknown actuator command";
		}
		return "";
	}

	json w_ActuatorBase::actuatorReply(const json &j, const string &error)
	{
		json reply = {{"module", getName()}, {"cmd", j["cmd"]}, {"bSuccess", error.empty()}};
		if (j.contains("requestId"))
		{
			reply["requestId"] = j["requestId"];
		}
		if (!error.empty())
		{
			reply["error"] = error;
		}
		if (j["cmd"] != "getStatus" && j["cmd"] != "keepAlive")
		{
			reply["config"] = actuatorConfig();
		}
		reply["status"] = {{"id", m_id},
		                   {"mode", m_mode},
		                   {"power", m_bfSet.b(actuator_power)},
		                   {"move", m_bfSet.b(actuator_move)},
		                   {"alarm", bAlarm()},
		                   {"complete", bComplete()},
		                   {"ready", m_bfStatus.b(actuator_ready)},
		                   {"powered", m_bfStatus.b(actuator_powered)},
		                   {"moving", m_bfStatus.b(actuator_moving)},
		                   {"p", m_p.get()},
		                   {"s", m_s.get()},
		                   {"c", m_c.get()},
		                   {"a", m_a.get()},
		                   {"b", m_b.get()}};
		return reply;
	}

	void w_ActuatorBase::setBitFlag(ACTUATOR_BF_SET bf)
	{
		m_bfSet.set(bf);
	}

	void w_ActuatorBase::setLastCmdTime(void)
	{
		m_tLastCmdNs = getTns();
	}

	bool w_ActuatorBase::bCmdTimeout(void)
	{
		uint64_t t = getTns();
		IF_F(t - m_tLastCmdNs < m_tCmdTimeoutNs);

		return true;
	}

	void w_ActuatorBase::update(void)
	{
		IF_(!check());
	}

}
