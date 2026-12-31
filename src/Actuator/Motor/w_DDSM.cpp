#include "w_DDSM.h"
#include "../../Instance/JsonOrder.h"
#ifdef WITH_IO
#include "../../IO/w_SerialPort.h"
#endif
#ifdef WITH_PROTOCOL
#include "../../Protocol/w_JSONBase.h"
#endif

namespace kai
{
	static bool validID(int id)
	{
		// 0xC8 is the single-motor discovery address.
		return id >= 1 && id <= 253 && id != 0xC8;
	}

	static string validateDDSM(const json &config)
	{
		if (!config.is_object())
		{
			return "Expected config";
		}

		struct Limit
		{
			string m_key;
			int m_min;
			int m_max;
		};

		static const Limit limits[] = {
		    {"s", -330, 330}, {"c", -32767, 32767}, {"p", 0, 32767},
		    {"a", 0, 255}, {"b", 0, 1}};
		for (const auto &limit : limits)
		{
			const json *target = jK(config, limit.m_key + "Target");
			const json *range = jK(config, limit.m_key + "Range");
			if (target &&
			    (!target->is_number_integer() || *target < limit.m_min || *target > limit.m_max))
			{
				return "Invalid DDSM target: " + limit.m_key;
			}
			if (range && (!range->is_array() || range->size() != 2 || (*range)[0] < limit.m_min ||
			              (*range)[1] > limit.m_max))
			{
				return "Range exceeds DDSM limits: " + limit.m_key;
			}
		}
		const json *origin = jK(config, "pOrigin");
		if (origin && (!origin->is_number_integer() || *origin < 0 || *origin > 32767))
		{
			return "Position origin must be in 0–32767";
		}
		const json *timeout = jK(config, "tCmdTimeoutNs");
		if (timeout && (*timeout < 250 * kNsPerMs || *timeout > 5 * kNsPerSec))
		{
			return "Command timeout must be 250–5000 ms";
		}
		return "";
	}

	w_DDSM::w_DDSM()
	{
		m_id = 1;
		m_mode = ddsm_speed;
		m_position.m_vRange = Vector2f(0, 32767);
		m_speed.m_vRange = Vector2f(-330, 330);
		m_current.m_vRange = Vector2f(-32767, 32767);
		m_acceleration.m_vRange = Vector2f(0, 255);
		m_brake.m_vRange = Vector2f(0, 1);
	}

	w_DDSM::~w_DDSM()
	{
		stop();
		DEL(m_pTr);
	}

	bool w_DDSM::loadConfig(void)
	{
		IF_F(!w_ActuatorBase::loadConfig());
		IF_Le_F(!validID(m_id) || m_mode < ddsm_current || m_mode > ddsm_pos,
		        "Invalid DDSM ID or mode");

		// Only an explicit launch request can own a move without a command client.
		const json &config = *m_pJ;
		m_standalone = config.contains("standaloneNoFeedback") &&
		               config["standaloneNoFeedback"] == true &&
		               m_bfSet.readBit(actuator_power) && m_bfSet.readBit(actuator_move);
		if (m_standalone)
		{
			IF_Le_F(m_mode == ddsm_pos || m_bfSet.readBit(actuator_setID),
			        "Standalone output requires speed or current mode and a fixed ID");
			const ACTUATOR_V &axis = m_mode == ddsm_speed ? m_speed : m_current;
			const float limit = m_mode == ddsm_speed ? 330.f : 32767.f;
			const float target = axis.m_vTarget;
			IF_Le_F(!std::isfinite(target) || std::trunc(target) != target ||
			            std::abs(target) > limit ||
			        target < axis.m_vRange.x() ||
			            target > axis.m_vRange.y(),
			        "Invalid standalone target");
		}
		m_allowNoFeedback = m_standalone;
		m_txGeneration = 0;

		DEL(m_pTr);
		m_pTr = createThread(jK(*m_pJ, "threadR"), "threadR");
		NULL_F(m_pTr);

		return true;
	}

	bool w_DDSM::saveConfig(bool bExport)
	{
		IF_F(!w_ActuatorBase::saveConfig(false));
		IF_F(m_pTr && !m_pTr->saveConfig(false));

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_DDSM::link(InstanceMgr *pM)
	{
		IF_F(!w_ActuatorBase::link(pM));
		const json &config = *m_pJ;

		string instanceName;
		jKv(config, "d_BytePacketStreamOut", instanceName);
		m_pBpStreamout =
		    dynamic_cast<d_BytePacketStream *>(
		        static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(!m_pBpStreamout, "d_BytePacketStreamOut not found: " + instanceName);

#ifdef WITH_IO
		if (jKv(config, "w_SerialPort", instanceName))
		{
			m_pSerial =
			    dynamic_cast<w_SerialPort *>(
			        static_cast<w_ModuleBase *>(pM->findModule(instanceName)));
			IF_Le_F(!m_pSerial, "Serial port not found: " + instanceName);
		}
#endif
		IF_Le_F(m_standalone && !m_pSerial, "Standalone output requires a linked w_SerialPort");
		if (jKv(config, "d_BytePacketStreamIn", instanceName))
		{
			m_pBpStreamin = dynamic_cast<d_BytePacketStream *>(
			    static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
			IF_Le_F(!m_pBpStreamin, "d_BytePacketStreamIn not found: " + instanceName);
		}
		return true;
	}

	bool w_DDSM::start(void)
	{
		NULL_F(m_pT);
		NULL_F(m_pTr);
		IF_F(!m_pT->startThread(getUpdate, this));
		if (m_pBpStreamin && !m_pTr->startThread(getUpdateR, this))
		{
			m_pT->join();
			return false;
		}
		return true;
	}

	void w_DDSM::stop(void)
	{
		if (m_pT)
		{
			m_pT->join();
		}
		if (m_pTr)
		{
			m_pTr->join();
		}
	}

	bool w_DDSM::check(void)
	{
		return m_pBpStreamout && w_ActuatorBase::check();
	}

	void w_DDSM::console(void *pConsole)
	{
		NULL_(pConsole);
		std::lock_guard lock(m_actuatorMutex);
		w_ActuatorBase::console(pConsole);
		if (m_pBpStreamin)
		{
			auto *pC = static_cast<w_Console *>(pConsole);
			if (m_standalone)
			{
				pC->addMsg(m_driving ? "Standalone output active" : "Standalone waiting for serial",
				           1);
			}
			pC->addMsg(connected()
			               ? "Mode: " + i2str(m_feedbackMode) + " Error: " + i2str(m_errorCode)
			               : "Waiting for motor feedback",
			           1);
		}
	}

	void w_DDSM::jsonCmd(const json &request, void *pJSONBase)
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
			reply = actuatorReply(request, motorCommand(cmd, request));
			json &status = reply["status"];
			status["connected"] = connected();
			const bool ready = outputReady(false);
			status["ready"] = ready;
			if (m_pSerial)
			{
				status["serialOpen"] = serialGeneration() != 0;
			}
			status["txReady"] = outputReady(true);
			status["txActive"] = m_driving;
			status["txCount"] = m_txCount;
			status["rxCount"] = m_rxCount;
			status["rxBytes"] = m_rxBytes;
			status["allowNoFeedback"] = m_allowNoFeedback;
			status["standaloneNoFeedback"] = m_standalone;
			status["mode"] = m_feedbackMode;
			status["findingID"] = m_findID || m_tFindID;
			status["complete"] = ready && m_mode == ddsm_pos && bComplete();
			status["temperature"] = m_temperature;
			status["errorCode"] = m_errorCode;
			status["ageMs"] =
			    m_tFeedback ? static_cast<int64_t>((getTns() - m_tFeedback) / kNsPerMs) : -1;
		}
		const JsonOrder order(reply, JsonOrder::Reply::Actuator);
		static_cast<w_JSONBase *>(pJSONBase)->sendJson(reply);
#endif
	}

	string w_DDSM::motorCommand(const string &cmd, const json &request)
	{
		if (cmd == "getConfig" || cmd == "getStatus")
		{
			return "";
		}
		if (!m_pT || !m_pT->bRun())
		{
			return "DDSM is stopped";
		}
		if (!m_pBpStreamout || (!m_pBpStreamin && !m_pSerial))
		{
			return "DDSM control requires a managed output stream";
		}
		const bool allowNoFeedback =
		    request.contains("allowNoFeedback") && request["allowNoFeedback"] == true;
		if (cmd == "stop" ||
		    ((cmd == "move" || cmd == "power") && request.contains("on") && request["on"] == false))
		{
			stopOutput();
			return actuatorCommand(cmd, request);
		}
		if (cmd == "brake")
		{
			if (m_mode != ddsm_speed || !outputReady(allowNoFeedback))
			{
				return "Braking requires speed mode";
			}
			if (!connected())
			{
				sendMode();
			}
			stopOutput(true);
			return "";
		}
		if (cmd == "keepAlive")
		{
			if (!m_bfSet.readBit(actuator_move) || bCmdTimeout())
			{
				return "Motion stopped";
			}
			setLastCmdTime();
			return "";
		}
		if (m_bfSet.readBit(actuator_move) || m_driving)
		{
			return "Stop before changing settings";
		}
		if (m_findID || m_tFindID || m_bfSet.readBit(actuator_setID) ||
		    m_bfSet.readBit(actuator_setMode))
		{
			return "Waiting for ID or mode change";
		}
		if (cmd == "findID" || cmd == "selectID" || cmd == "setID")
		{
			if (!m_pBpStreamin && cmd != "selectID")
			{
				return "Motor ID discovery and programming require a receive stream";
			}
			return addressCommand(cmd, request);
		}
		if (cmd == "setConfig")
		{
			const json config = request.value("config", json());
			const string error = validateDDSM(config);
			return error.empty() ? applyConfig(config) : error;
		}
		if (cmd == "setMode")
		{
			const json *mode = jK(request, "mode");
			if (!mode || !mode->is_number_integer() || *mode < ddsm_current || *mode > ddsm_pos)
			{
				return "Use mode 1, 2 or 3";
			}
			if (!serialGeneration())
			{
				return "Serial port is closed";
			}
			if (!connected() && (!allowNoFeedback || *mode == ddsm_pos))
			{
				return "Wait for motor feedback";
			}
			if (*mode == ddsm_pos && std::abs(m_speed.get()) >= 10)
			{
				return "Slow below 10 RPM before selecting position mode";
			}
			m_tFeedback = 0;
		}
		if (cmd == "move" || cmd == "gotoOrigin" || cmd == "power")
		{
			if (!outputReady(allowNoFeedback))
			{
				return "Check the serial port, motor feedback, faults and selected mode";
			}
			if (cmd != "power" && !m_bfSet.readBit(actuator_power))
			{
				return "Enable output first";
			}
			m_txGeneration = serialGeneration();
			if (cmd == "move")
			{
				return startMove(request, allowNoFeedback);
			}
			if (cmd == "gotoOrigin")
			{
				if (m_mode != ddsm_pos || m_origin < m_position.m_vRange.x() ||
				    m_origin > m_position.m_vRange.y())
				{
					return "Select position mode and an origin within its limits";
				}
				gotoOrigin();
				m_bfSet.clear(actuator_gotoOrigin);
				move(true);
				return "";
			}
		}
		if (cmd == "clearAlarm")
		{
			return "DDSM115 faults are reported by the motor and cannot be cleared by command";
		}
		return actuatorCommand(cmd, request);
	}

	string w_DDSM::addressCommand(const string &cmd, const json &request)
	{
		if (m_bfSet.readBit(actuator_power))
		{
			return "Disable output before changing motor ID";
		}
		if (cmd != "selectID" &&
		    (!request.contains("singleMotor") || request["singleMotor"] != true))
		{
			return "Confirm only one motor is connected";
		}
		if (cmd == "setID" && !connected())
		{
			return "Find a motor before writing its ID";
		}
		if (cmd == "findID")
		{
			m_findID = true;
		}
		else
		{
			const json *id = jK(request, "id");
			if (!id || !id->is_number_integer() || *id < 1 || *id > 253 || !validID(id->get<int>()))
			{
				return "Use ID 1–253, excluding 200";
			}
			m_id = id->get<int>();
			if (cmd == "setID")
			{
				setBitFlag(actuator_setID);
			}
		}
		m_rx.clear();
		m_tFeedback = 0;
		m_temperature = -1;
		m_bfStatus.clearAll();
		return "";
	}

	string w_DDSM::startMove(const json &request, bool allowNoFeedback)
	{
		if (!request.contains("on") || request["on"] != true ||
		    (request.contains("mode") && request["mode"] != m_mode))
		{
			return "Check the move flag and selected mode";
		}
		if (const json *target = jK(request, "target"))
		{
			// Install the selected target and start in the same critical section.
			ACTUATOR_V *values[] = {nullptr, &m_current, &m_speed, &m_position};
			ACTUATOR_V *value = values[m_mode];
			if (!target->is_number_integer() || *target < value->m_vRange.x() ||
			    *target > value->m_vRange.y())
			{
				return "Target outside the configured limits";
			}
			value->setTarget(target->get<float>());
		}
		m_allowNoFeedback = allowNoFeedback && m_mode != ddsm_pos;
		move(true);
		return "";
	}

	bool w_DDSM::connected(void)
	{
		return m_tFeedback && getTns() - m_tFeedback < kNsPerSec;
	}

	bool w_DDSM::outputReady(bool allowNoFeedback)
	{
		if (!serialGeneration() || bAlarm() || m_bfSet.readBit(actuator_setMode) || m_findID ||
		    m_tFindID)
		{
			return false;
		}
		// A received mode mismatch must never be treated as missing feedback.
		return connected() ? m_feedbackMode == m_mode : allowNoFeedback && m_mode != ddsm_pos;
	}

	uint64_t w_DDSM::serialGeneration(void)
	{
#ifdef WITH_IO
		if (m_pSerial)
		{
			return m_pSerial->openGeneration();
		}
#endif
		return 1; // Standalone packet streams have no serial connection to monitor.
	}

	void w_DDSM::sendMode(void)
	{
		sendFrame(
		    {static_cast<uint8_t>(m_id), 0xA0, 0, 0, 0, 0, 0, 0, 0, static_cast<uint8_t>(m_mode)});
	}

	void w_DDSM::sendFrame(vector<uint8_t> data)
	{
		if (data[1] != 0xA0)
		{
			data[9] = crc8Maxim(data.data(), 9);
			m_query = data[1] == 0x74;
		}
		m_tRequest = getTns();
		m_pBpStreamout->add({{data, m_tRequest}});
	}

	void w_DDSM::setOutput(int16_t value, bool brake)
	{
		const bool speed = m_mode == ddsm_speed;
		// If a current-mode switch is lost, limit acceleration in the default speed loop.
		const bool unconfirmedCurrent =
		    m_mode == ddsm_current && value && m_allowNoFeedback && !connected();
		uint8_t ramp = 0;
		if (speed)
		{
			ramp = static_cast<uint8_t>(std::clamp(m_acceleration.getTarget(), 0.f, 255.f));
		}
		else if (unconfirmedCurrent)
		{
			ramp = 255;
		}
		const uint8_t hold = speed && brake ? 0xFF : 0;
		sendFrame(
		    {static_cast<uint8_t>(m_id), 0x64, static_cast<uint8_t>(value >> 8),
		     static_cast<uint8_t>(value), 0, 0, ramp, hold, 0, 0});
	}

	void w_DDSM::stopOutput(bool brake)
	{
		move(false);
		if (m_driving || brake)
		{
			// Zero in position mode means move to the zero angle. Exit that loop instead.
			if (m_mode == ddsm_pos || (connected() && m_feedbackMode == ddsm_pos))
			{
				m_mode = ddsm_speed;
				sendMode();
				m_tFeedback = 0;
			}
			else
			{
				const int repeats = m_allowNoFeedback ? 3 : 1;
				for (int i = 0; i < repeats; ++i)
				{
					setOutput(0, brake);
				}
			}
		}
		m_driving = false;
		m_allowNoFeedback = false;
		m_standalone = false;
	}

	void w_DDSM::readCMD(void)
	{
		vector<BYTE_PACKET> packets;
		m_pBpStreamin->get(packets, m_tLastPacket);
		std::lock_guard lock(m_actuatorMutex);
		for (const BYTE_PACKET &packet : packets)
		{
			m_tLastPacket = packet.m_tStamp;
			m_rxBytes += packet.m_vB.size();
			if (m_findID || (!m_driving && packet.m_tStamp < m_tRequest))
			{
				continue;
			}
			m_rx.insert(m_rx.end(), packet.m_vB.begin(), packet.m_vB.end());
			size_t offset = 0;
			while (offset + kDDSMCommandBytes <= m_rx.size())
			{
				uint8_t *data = m_rx.data() + offset;
				if ((!m_tFindID && data[0] != m_id) || !validID(data[0]) ||
				    data[1] < ddsm_current || data[1] > ddsm_pos || crc8Maxim(data, 9) != data[9])
				{
					++offset;
					continue;
				}

				++m_rxCount;
				m_id = data[0];
				m_tFindID = 0;
				m_tFeedback = packet.m_tStamp;
				m_feedbackMode = data[1];
				m_current.set(static_cast<int16_t>(data[2] << 8 | data[3]));
				m_speed.set(static_cast<int16_t>(data[4] << 8 | data[5]));
				// DDSM115 uses the same reply header for 0x74 queries and 0x64 drive commands.
				if (m_query)
				{
					m_temperature = data[6];
					m_position.set(std::round(data[7] * 32767.f / 255.f));
				}
				else
				{
					m_position.set(data[6] << 8 | data[7]);
				}
				m_errorCode = data[8];
				m_bfStatus.clearAll();
				m_bfStatus.set(m_errorCode ? actuator_alarm : actuator_ready);
				if (m_speed.get() != 0)
				{
					m_bfStatus.set(actuator_moving);
				}
				// A later frame in this batch must not mask a fault or conflicting mode.
				if (m_driving && (m_errorCode || m_feedbackMode != m_mode))
				{
					stopOutput();
					power(false);
				}
				offset += kDDSMCommandBytes;
			}
			m_rx.erase(m_rx.begin(), m_rx.begin() + offset);
		}
	}

	void w_DDSM::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();
			if (!m_pT->bRun())
			{
				break;
			}
			std::lock_guard lock(m_actuatorMutex);
			// The serial worker may start after the actuator. Bind once, never rearm on reconnect.
			if (m_standalone && !m_txGeneration)
			{
				m_txGeneration = serialGeneration();
				if (!m_txGeneration)
				{
					continue;
				}
			}
			const uint8_t id = m_id;
			const uint64_t now = getTns();
			// Leave one serial cycle between the last addressed query and discovery.
			if (m_findID)
			{
				m_findID = false;
				m_tFindID = now;
				sendFrame({0xC8, 0x64, 0, 0, 0, 0, 0, 0, 0, 0});
				continue;
			}
			if (m_tFindID && now - m_tFindID < kNsPerSec / 2)
			{
				continue;
			}
			m_tFindID = 0;
			if (m_bfSet.readBit(actuator_setID, true))
			{
				for (int i = 0; i < 5; i++)
				{
					sendFrame({0xAA, 0x55, 0x53, id, 0, 0, 0, 0, 0, 0});
				}
				continue;
			}
			if (m_bfSet.readBit(actuator_setMode, true))
			{
				sendMode();
				continue;
			}

			// A linked serial port keeps viewer controls active even with no receive stream.
			// Legacy output-only streams without this link are driven by their parent.
			if (m_pBpStreamin || m_pSerial)
			{
				if (!m_bfSet.readBit(actuator_power) || !m_bfSet.readBit(actuator_move) ||
				    !outputReady(m_allowNoFeedback) || (!m_standalone && bCmdTimeout()) ||
				    (m_pSerial && m_txGeneration != serialGeneration()))
				{
					if (m_driving || m_bfSet.readBit(actuator_move))
					{
						stopOutput();
						power(false);
					}
					else if (m_pBpStreamin && m_ieReadStatus.update(now))
					{
						sendFrame({id, 0x74, 0, 0, 0, 0, 0, 0, 0, 0});
					}
					continue;
				}
			}
			if (!m_ieSendCMD.update(now))
			{
				continue;
			}
			if (m_allowNoFeedback && !connected())
			{
				// Reassert the requested loop before each unconfirmed target.
				sendMode();
			}
			if (m_mode == ddsm_speed)
			{
				setOutput(std::clamp(m_speed.getTarget(), -330.f, 330.f), m_brake.getTarget() > 0);
			}
			else if (m_mode == ddsm_current)
			{
				setOutput(std::clamp(m_current.getTarget(), -32767.f, 32767.f));
			}
			else if (m_mode == ddsm_pos)
			{
				setOutput(std::clamp(m_position.getTarget(), 0.f, 32767.f));
			}
			++m_txCount;
			m_driving = true;
		}
		std::lock_guard lock(m_actuatorMutex);
		stopOutput();
		power(false);
#ifdef WITH_IO
		// The serial writer is asynchronous. Let it consume the final zero before teardown.
		if (m_pSerial && m_txGeneration && m_tRequest)
		{
			m_pSerial->waitForWrite(m_tRequest, m_txGeneration);
		}
#endif
	}

	void w_DDSM::updateR(void)
	{
		while (m_pTr->bRun())
		{
			m_pTr->autoFPS();
			readCMD();
		}
	}
}
