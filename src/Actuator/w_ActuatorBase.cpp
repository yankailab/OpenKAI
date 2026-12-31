// Created on: May 16, 2019
// Author: yankai
#include "w_ActuatorBase.h"
#include "../Instance/JsonOrder.h"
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
		m_position.init();
		m_speed.init();
		m_acceleration.init();
		m_brake.init();
		m_current.init();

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
		const json &config = *m_pJ;

		jKv(config, "id", m_id);
		jKv(config, "mode", m_mode);

		jKv(config, "pOrigin", m_origin);
		jKv(config, "p", m_position.m_value);
		jKv(config, "pTarget", m_position.m_vTarget);
		jKv(config, "pErr", m_position.m_vErr);
		jKv<float>(config, "pRange", m_position.m_vRange);

		jKv(config, "s", m_speed.m_value);
		jKv(config, "sTarget", m_speed.m_vTarget);
		jKv(config, "sErr", m_speed.m_vErr);
		jKv<float>(config, "sRange", m_speed.m_vRange);

		jKv(config, "a", m_acceleration.m_value);
		jKv(config, "aTarget", m_acceleration.m_vTarget);
		jKv(config, "aErr", m_acceleration.m_vErr);
		jKv<float>(config, "aRange", m_acceleration.m_vRange);

		jKv(config, "b", m_brake.m_value);
		jKv(config, "bTarget", m_brake.m_vTarget);
		jKv(config, "bErr", m_brake.m_vErr);
		jKv<float>(config, "bRange", m_brake.m_vRange);

		jKv(config, "c", m_current.m_value);
		jKv(config, "cTarget", m_current.m_vTarget);
		jKv(config, "cErr", m_current.m_vErr);
		jKv<float>(config, "cRange", m_current.m_vRange);

		jKv(config, "tCmdTimeoutNs", m_tCmdTimeoutNs);
		jKv(config, "tIntCheckAlarm", m_ieCheckAlarm.m_tInterval);
		jKv(config, "tIntReadStatus", m_ieReadStatus.m_tInterval);
		jKv(config, "tIntSendCMD", m_ieSendCMD.m_tInterval);

		bool bf;

		bf = 0;
		jKv(config, "bfSetPower", bf);
		if (bf)
		{
			m_bfSet.set(actuator_power);
		}

		bf = 0;
		jKv(config, "bfSetID", bf);
		if (bf)
		{
			m_bfSet.set(actuator_setID);
		}

		bf = 0;
		jKv(config, "bfSetMode", bf);
		if (bf)
		{
			m_bfSet.set(actuator_setMode);
		}

		bf = 0;
		jKv(config, "bfGotoOrigin", bf);
		if (bf)
		{
			m_bfSet.set(actuator_gotoOrigin);
		}

		bf = 0;
		jKv(config, "bfClearAlarm", bf);
		if (bf)
		{
			m_bfSet.set(actuator_clearAlarm);
		}

		bf = 0;
		jKv(config, "bfMove", bf);
		if (bf)
		{
			m_bfSet.set(actuator_move);
		}

		return true;
	}

	bool w_ActuatorBase::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		config.update(actuatorConfig());
		for (const auto &[key, pValue] : actuatorValues())
		{
			config[key] = pValue->get();
		}
		config["bfSetPower"] = m_bfSet.readBit(actuator_power);
		config["bfSetID"] = m_bfSet.readBit(actuator_setID);
		config["bfSetMode"] = m_bfSet.readBit(actuator_setMode);
		config["bfGotoOrigin"] = m_bfSet.readBit(actuator_gotoOrigin);
		config["bfClearAlarm"] = m_bfSet.readBit(actuator_clearAlarm);
		config["bfMove"] = m_bfSet.readBit(actuator_move);

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_ActuatorBase::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));
		const json &config = *m_pJ;

		string instanceName = "";
		jKv(config, "w_ActuatorBase", instanceName);
		m_pParent = static_cast<w_ActuatorBase *>(pM->findModule(instanceName));

		instanceName = "";
		jKv(*m_pJ, "w_TransformRigid", instanceName);
		m_pTf = dynamic_cast<w_TransformRigid *>(
		    static_cast<w_ModuleBase *>(pM->findModule(instanceName)));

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
		constexpr int kDisplayDigits = 5;

		pC->addMsg("ID: " + i2str(m_id), 1);

		ACTUATOR_V *pV;

		pV = pos();
		pC->addMsg("p=" + f2str(pV->m_value) +
		               ", pT=" + f2str(pV->m_vTarget) +
		               ", pRange=[" +
		               f2str(pV->m_vRange.x(), kDisplayDigits) + ", " +
		               f2str(pV->m_vRange.y(), kDisplayDigits) + "]" +
		               ", pOrigin=" + f2str(m_origin) +
		               ", pE=" + f2str(pV->m_vErr),
		           1);

		pV = speed();
		pC->addMsg("s=" + f2str(pV->m_value) +
		               ", sT=" + f2str(pV->m_vTarget) +
		               ", sRange=[" +
		               f2str(pV->m_vRange.x(), kDisplayDigits) + ", " +
		               f2str(pV->m_vRange.y(), kDisplayDigits) + "]" +
		               ", sE=" + f2str(pV->m_vErr),
		           1);

		pV = accel();
		pC->addMsg("a=" + f2str(pV->m_value) +
		               ", aT=" + f2str(pV->m_vTarget) +
		               ", aRange=[" +
		               f2str(pV->m_vRange.x(), kDisplayDigits) + ", " +
		               f2str(pV->m_vRange.y(), kDisplayDigits) + "]" +
		               ", aE=" + f2str(pV->m_vErr),
		           1);

		pV = brake();
		pC->addMsg("b=" + f2str(pV->m_value) +
		               ", bT=" + f2str(pV->m_vTarget) +
		               ", bRange=[" +
		               f2str(pV->m_vRange.x(), kDisplayDigits) + ", " +
		               f2str(pV->m_vRange.y(), kDisplayDigits) + "]" +
		               ", bE=" + f2str(pV->m_vErr),
		           1);

		pV = current();
		pC->addMsg("c=" + f2str(pV->m_value) +
		               ", cT=" + f2str(pV->m_vTarget) +
		               ", cRange=[" +
		               f2str(pV->m_vRange.x(), kDisplayDigits) + ", " +
		               f2str(pV->m_vRange.y(), kDisplayDigits) + "]" +
		               ", cE=" + f2str(pV->m_vErr),
		           1);
	}

	void w_ActuatorBase::jsonCmd(const json &request, void *pJSONBase)
	{
#ifdef WITH_PROTOCOL
		string cmd;
		if (!pJSONBase || !jKv(request, "cmd", cmd))
		{
			return;
		}
		json reply;
		{
			std::lock_guard lock(m_actuatorMutex);
			reply = actuatorReply(request, actuatorCommand(cmd, request));
		}
		const JsonOrder order(reply, JsonOrder::Reply::Actuator);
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
		m_position.setTarget(m_origin);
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
		IF_F(!m_position.bComplete());

		return true;
	}

	bool w_ActuatorBase::bAlarm(void)
	{
		return m_bfStatus.readBit(actuator_alarm);
	}

	ACTUATOR_V *w_ActuatorBase::pos(void)
	{
		return &m_position;
	}

	ACTUATOR_V *w_ActuatorBase::speed(void)
	{
		return &m_speed;
	}

	ACTUATOR_V *w_ActuatorBase::accel(void)
	{
		return &m_acceleration;
	}

	ACTUATOR_V *w_ActuatorBase::brake(void)
	{
		return &m_brake;
	}

	ACTUATOR_V *w_ActuatorBase::current(void)
	{
		return &m_current;
	}

	std::array<std::pair<string, ACTUATOR_V *>, 5> w_ActuatorBase::actuatorValues(void)
	{
		return {{{"p", &m_position},
		         {"s", &m_speed},
		         {"a", &m_acceleration},
		         {"b", &m_brake},
		         {"c", &m_current}}};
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
		// Preserve the first error when a patch also includes the read-only id.
		if (JsonOrder::actuatorIdFirst(config))
		{
			return "Unknown or read-only parameter: id";
		}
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

	string w_ActuatorBase::actuatorCommand(const string &cmd, const json &request)
	{
		if (cmd == "getConfig" || cmd == "getStatus")
		{
			return "";
		}
		if (cmd == "setConfig")
		{
			return applyConfig(request.value("config", json()));
		}
		if (cmd == "saveConfig")
		{
			if (m_bfSet.readBit(actuator_move) || m_bfSet.readBit(actuator_power))
			{
				return "Disable output before saving";
			}
			return saveConfig(true) ? "" : "Could not save the launch configuration";
		}
		if (cmd == "setMode" || cmd == "setID")
		{
			const string key = cmd == "setMode" ? "mode" : "id";
			const json *pValue = jK(request, key);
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
			if (!jKv(request, "on", on))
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

	json w_ActuatorBase::actuatorReply(const json &request, const string &error)
	{
		json reply = {{"module", getName()}, {"cmd", request["cmd"]}, {"bSuccess", error.empty()}};
		if (request.contains("requestId"))
		{
			reply["requestId"] = request["requestId"];
		}
		if (!error.empty())
		{
			reply["error"] = error;
		}
		if (request["cmd"] != "getStatus" && request["cmd"] != "keepAlive")
		{
			reply["config"] = actuatorConfig();
		}
		reply["status"] = {{"id", m_id},
		                   {"mode", m_mode},
		                   {"power", m_bfSet.readBit(actuator_power)},
		                   {"move", m_bfSet.readBit(actuator_move)},
		                   {"alarm", bAlarm()},
		                   {"complete", bComplete()},
		                   {"ready", m_bfStatus.readBit(actuator_ready)},
		                   {"powered", m_bfStatus.readBit(actuator_powered)},
		                   {"moving", m_bfStatus.readBit(actuator_moving)},
		                   {"p", m_position.get()},
		                   {"s", m_speed.get()},
		                   {"c", m_current.get()},
		                   {"a", m_acceleration.get()},
		                   {"b", m_brake.get()}};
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
		const uint64_t nowNs = getTns();
		IF_F(nowNs - m_tLastCmdNs < m_tCmdTimeoutNs);

		return true;
	}

	void w_ActuatorBase::update(void)
	{
		IF_(!check());
	}

}
