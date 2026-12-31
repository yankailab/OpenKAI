#include "w_SporSensor.h"
#include "../../Protocol/w_JSONBase.h"
#include "../../UI/w_Console.h"

#include <spor/detail/json.hpp>
#include <arpa/inet.h>
#include <cctype>
#include <cmath>
#include <limits>
#include <set>

namespace kai
{
	namespace
	{
		void choices(json &field, std::initializer_list<const char *> names)
		{
			field["choices"] = json::array();
			int index = 0;
			for (const char *name : names)
			{
				field["choices"].push_back({{"value", index++}, {"label", name}});
			}
		}

		json &addField(json &fields, const string &key, const string &type, const string &category,
		               const json &value, bool nullable = false, const string &hint = "")
		{
			fields.push_back({{"key", key},
			                  {"type", type},
			                  {"category", category},
			                  {"default", value},
			                  {"nullable", nullable},
			                  {"hint", hint}});
			return fields.back();
		}

		json &addInteger(json &fields, const string &key, const string &category, const json &value,
		                 double min, double max, bool nullable = false)
		{
			auto &field = addField(fields, key, "int", category, value, nullable);
			field["min"] = min;
			field["max"] = max;
			return field;
		}

		json &addNumber(json &fields, const string &key, const string &category, double min,
		                double max)
		{
			auto &field = addField(fields, key, "float", category, nullptr, true);
			field["min"] = min;
			field["max"] = max;
			return field;
		}

		json makeSporSchema()
		{
			json fields = json::array();
			addField(fields, "address", "string", "Connection", "192.168.80.8");
			addField(fields, "localAddress", "string", "Connection", "", false,
			         "Empty uses the OS route to the sensor.");
			addField(fields,
			         "sensorId", "string", "Connection", "", false,
			         "Sensor serial/topic ID; recommended when multicast discovery is unreliable.");
			addField(fields, "protocolVersion", "string", "Connection", "2.6.0.2");
			addInteger(fields, "controlPort", "Connection", 10061, 1, 65535);
			addInteger(fields, "notificationPort", "Connection", 10063, 1, 65535);
			addInteger(fields, "dataPort", "Connection", 10062, 4, 65535);
			addInteger(fields, "publishPort", "Connection", 0, 0, 65535)["hint"] =
			    "0 selects the effective data port minus 3.";
			addInteger(fields, "timeoutMs", "Connection", 3000, 1, 600000);
			addInteger(fields, "streamTimeoutMs", "Connection", 3000, 1, 600000)["hint"] =
			    "Profile receive timeout. Increase for infrequent external or software triggers.";
			addInteger(fields, "uiTimeoutMs", "Connection", 8000, 1, 600000);
			addInteger(fields, "reconnectMs", "Connection", 2000, 50, 600000);
			addField(fields, "ensureSdkServerEnabled", "bool", "Connection", true, false,
			         "Ensure SDK server and scan output are enabled before connecting.");
			addField(fields, "useDiscoveredPorts", "bool", "Connection", true, false,
				"Use the ports reported by the sensor; configured native ports are used when disabled.");
			addField(fields, "autoStart", "bool", "Acquisition", true);
			choices(addInteger(fields, "scanMode", "Acquisition", 1, 0, 2, true),
			        {"Image (no point cloud)", "Profile", "Point cloud"});
			addNumber(fields, "scanRateHz", "Acquisition", 0.000001,
			          std::numeric_limits<float>::max())["hint"] =
			    "Native rate setter; acknowledgment only. Use either this or verified frameRateHz.";
			addNumber(fields, "frameRateHz", "Acquisition", 0.000001,
			          std::numeric_limits<float>::max())["hint"] =
			    "Verified frame rate; current sensor limits apply.";
			choices(addInteger(fields, "triggerMode", "Acquisition", nullptr, 0, 3, true),
			        {"Continuous", "Encoder", "External input", "Software"});
			addField(fields, "externalTrigger", "bool", "Acquisition", nullptr, true,
			         "Gate acquisition on the external input.");
			addInteger(fields, "exposureUs", "Exposure and laser", nullptr, 1, UINT32_MAX,
			           true)["hint"] =
				"Single exposure mode, microseconds. Native acknowledgment only; sensor limits apply.";
			choices(addInteger(fields, "laserState", "Exposure and laser", nullptr, 0, 2, true),
			        {"Triggered", "Always on", "Off"});
			choices(
			    addInteger(fields, "laserTimingMode", "Exposure and laser", nullptr, 0, 1, true),
			    {"Normally", "Strobe"});
			addNumber(fields, "laserPower", "Exposure and laser", 0, 100)["hint"] =
			    "Vendor power scale 0–100; not optical watts.";
			addField(fields, "brightnessEnabled", "bool", "Exposure and laser", nullptr, true,
			         "Collect per-point intensity.");
			addField(fields, "measurementOutputEnabled", "bool", "SDK output", nullptr, true,
				"Configure SDK measurement output; scan output stays enabled. Measurement data is not published by this module.");
			for (const char *key :
				 {"areaXRangeMm", "areaZRangeMm", "areaXStartMm", "areaZStartMm"})
			{
				addNumber(fields, key, "Sensor area",
				       string(key).find("Range") != string::npos ? 0.000001 : -1e9, 1e9)["hint"] =
					"Millimetres. Set all four area fields together or preserve all four. Native acknowledgment only.";
			}
			for (const char *key : {"transformXmm", "transformYmm", "transformZmm",
			                        "transformXdeg", "transformYdeg", "transformZdeg"})
			{
				addNumber(fields, key, "Sensor transformation", -1e9, 1e9)["hint"] =
				    "Manual sensor alignment: translations in millimetres, rotations in degrees.";
			}
			for (const char *kind : {"Gap", "Median", "Smoothing", "Decimation"})
			{
				for (const char *axis : {"X", "Y"})
				{
					const string prefix = string("filter") + kind + axis;
					addField(fields, prefix + "Enabled", "bool", "Filters", nullptr, true,
						"Requires profile/point-cloud mode and uniform spacing configured on the sensor.");
					addNumber(fields, prefix + "Amount", "Filters", 0,
					          std::numeric_limits<float>::max())["hint"] =
					    "Sensor units and limits; omitted partner preserves its current value.";
				}
			}
			addInteger(fields, "maxNotificationBytes", "Transport limits", 4 * 1024 * 1024, 1,
			           UINT32_MAX);
			addInteger(fields, "maxMessageBytes", "Transport limits", 64 * 1024 * 1024, 1,
			           UINT32_MAX);
			addInteger(fields, "maxFramesPerMessage", "Transport limits", 4096, 1, UINT32_MAX);
			addInteger(fields, "maxLinesPerGroup", "Transport limits", 64, 1, UINT32_MAX);
			addInteger(fields, "maxPointsPerLine", "Transport limits", 1024 * 1024, 1, UINT32_MAX);
			addInteger(fields, "maxPointsPerMessage", "Transport limits", 4 * 1024 * 1024, 1,
			           UINT32_MAX);
			addField(fields, "allowUnverifiedCompression", "bool", "Transport limits", false, false,
			    "Opt in to SDK compression formats that have not been verified on this sensor.");
			auto &side = addField(fields, "profileSide", "string", "Point cloud", "both");
			side["choices"] = json::array({{{"value", "both"}, {"label", "Both"}},
			                               {{"value", "top"}, {"label", "Top"}},
			                               {{"value", "bottom"}, {"label", "Bottom"}}});
			addInteger(fields, "pointStride", "Point cloud", 1, 1, 1048576);
			auto &color = addField(fields, "colorMode", "string", "Point cloud", "brightness");
			color["choices"] = json::array({{{"value", "brightness"}, {"label", "Intensity"}},
			                                {{"value", "solid"}, {"label", "Solid color"}}});
			addField(fields, "fallbackColor", "array", "Point cloud", json::array({1.0, 1.0, 1.0}),
			         false,
			         "RGB values in [0, 1], used for solid color and profiles without intensity.");
			auto &yOffset = addField(fields, "yOffsetM", "float", "Point cloud", 0.0, false,
			                "Profiles contain X/Z only. Publish Y at this position in metres.");
			yOffset["min"] = -1e6;
			yOffset["max"] = 1e6;
			for (auto &f : fields)
			{
				f["restart"] = f["category"] != "Point cloud";
			}
			return fields;
		}

		// This catalog is the single source for persistence, input validation and
		// the browser controls. Null device values preserve the sensor's setting.
		const json &sporSchema()
		{
			static const json schema = makeSporSchema();
			return schema;
		}

		void validateValue(const json &value, const json &spec)
		{
			const string key = spec["key"];
			const string type = spec["type"];
			if (value.is_null() && spec.value("nullable", false))
			{
				return;
			}
			bool valid = false;
			if (type == "bool")
			{
				valid = value.is_boolean();
			}
			else if (type == "int" || type == "float")
			{
				valid = (type != "int" || value.is_number_integer()) && value.is_number() &&
				        std::isfinite(value.get<double>()) &&
				        value.get<double>() >= spec["min"].get<double>() &&
				        value.get<double>() <= spec["max"].get<double>();
			}
			else if (type == "string")
			{
				valid = value.is_string();
				if (valid)
				{
					const string text = value.get<string>();
					valid = text.size() <= 128 && text.find('\0') == string::npos;
					if (valid && (key == "address" || key == "localAddress"))
					{
						in_addr address{};
						valid = (key == "localAddress" && text.empty()) ||
						        inet_pton(AF_INET, text.c_str(), &address) == 1;
					}
					if (valid && key == "protocolVersion")
					{
						valid = !text.empty();
					}
					if (valid && key == "sensorId")
					{
						for (unsigned char c : text)
						{
							if (!std::isalnum(c) && c != '_' && c != '-')
							{
								valid = false;
							}
						}
					}
				}
			}
			else if (key == "fallbackColor")
			{
				valid = value.is_array() && value.size() == 3;
				if (valid)
				{
					for (const auto &v : value)
					{
						if (!v.is_number() || !std::isfinite(v.get<double>()) || v < 0 || v > 1)
						{
							valid = false;
						}
					}
				}
			}
			if (valid && spec.contains("choices"))
			{
				valid = false;
				for (const auto &choice : spec["choices"])
				{
					if (choice["value"] == value)
					{
						valid = true;
					}
				}
			}
			if (!valid)
			{
				throw std::invalid_argument("Invalid value for " + key);
			}
		}

		json wireJson(const spor::wire::Value &value)
		{
			return json::parse(spor::detail::to_json(value));
		}

		constexpr const char *kTransformKeys[] = {"transformXmm", "transformYmm", "transformZmm",
		                               "transformXdeg", "transformYdeg", "transformZdeg"};

		template <class Operation>
		void applySetting(json &config, json &errors, std::initializer_list<string> keys,
		                  Operation operation)
		{
			bool selected = false;
			for (const auto &key : keys)
			{
				selected |= !config[key].is_null();
			}
			if (!selected)
			{
				return;
			}
			try
			{
				operation();
			}
			catch (const std::exception &cause)
			{
				for (const auto &key : keys)
				{
					if (!config[key].is_null())
					{
						errors[key] = cause.what();
					}
				}
			}
		}

		void applyTransformation(json &config,
		                         const std::unique_ptr<spor::SettingsClient> &settings)
		{
			auto transform = settings->transformation();
			double *values[] = {&transform.x_mm,      &transform.y_mm,      &transform.z_mm,
			                    &transform.x_degrees, &transform.y_degrees, &transform.z_degrees};
			for (size_t i = 0; i < 6; ++i)
			{
				const char *key = kTransformKeys[i];
				if (!config[key].is_null())
				{
					*values[i] = config[kTransformKeys[i]].get<double>();
				}
			}
			settings->set_transformation(transform);
		}

		void applyFilter(json &config, const std::unique_ptr<spor::SettingsClient> &settings,
		                 int axis, const spor::FilterKind &kind, const string &enabled,
		                 const string &amount)
		{
			const auto filterAxis = axis ? spor::FilterAxis::Y : spor::FilterAxis::X;
			auto filter = settings->filter_settings(kind, filterAxis);
			if (!config[enabled].is_null())
			{
				filter.enabled = config[enabled].get<bool>();
			}
			if (!config[amount].is_null())
			{
				filter.amount = config[amount].get<double>();
			}
			settings->set_filter(kind, filterAxis, filter.enabled, filter.amount);
		}

		json findModel(json &device, const string &active, const char *guid)
		{
			json global;
			json local;
			for (const auto &entry : device["models"])
			{
				if (entry["guid"] == guid)
				{
					if (entry["deviceId"] == active && !active.empty())
					{
						local = entry["model"]["value"];
					}
					else if (entry["deviceId"] == "")
					{
						global = entry["model"]["value"];
					}
				}
			}
			if (!local.is_null())
			{
				return local;
			}
			if (!global.is_null())
			{
				return global;
			}
			throw std::runtime_error(string("Parameter model unavailable: ") + guid);
		}

		json modelChild(const json &value, int index)
		{
			for (const auto &entry : value.at("group"))
			{
				if (entry.at("index") == index)
				{
					return entry.at("value");
				}
			}
			throw std::runtime_error("Parameter index unavailable: " + std::to_string(index));
		}

		void recordParameter(json &device, const string &key, const json &parameter,
		                     const char *member = "value")
		{
			device["values"][key] = parameter.at(member);
			if (parameter.contains("range") && parameter["range"].value("use", false))
			{
				device["limits"][key] = {{"min", parameter["range"].at("min")},
				                         {"max", parameter["range"].at("max")}};
			}
		}

		void readTrigger(json &device, const string &active)
		{
			const auto modelValues = findModel(
			    device, active, spor::SettingsClient::trigger_model_guid);
			const auto time = modelChild(modelValues, 2);
			recordParameter(device, "triggerMode", modelChild(modelValues, 0), "active_index");
			recordParameter(device, "frameRateHz", modelChild(time, 0));
			recordParameter(device, "scanRateHz", modelChild(time, 0));
			recordParameter(device, "externalTrigger", modelChild(time, 1));
			recordParameter(device, "maximumFrameRateHz", modelChild(modelValues, 1));
		}

		template <class Read>
		void inspectSetting(json &device, const string &name, Read read)
		{
			try
			{
				read();
			}
			catch (const std::exception &cause)
			{
				device["readbackErrors"][name] = cause.what();
			}
		}
	}

	w_SporSensor::w_SporSensor()
	{
		m_config = json::object();
		for (const auto &spec : sporSchema())
		{
			m_config[spec["key"].get<string>()] = spec["default"];
		}
	}

	w_SporSensor::~w_SporSensor()
	{
		if (m_pT)
		{
			m_pT->join();
		}
		close();
	}

	bool w_SporSensor::loadConfig(void)
	{
		IF_F(!w_ModuleBase::loadConfig());
		json patch = json::object();
		json errors;
		for (const auto &spec : sporSchema())
		{
			const string key = spec["key"];
			if (m_pJ->contains(key))
			{
				patch[key] = (*m_pJ)[key];
			}
		}
		if (!applyConfig(patch, false, errors))
		{
			LOG_E("Invalid SporSensor configuration: " + errors.dump());
			return false;
		}
		return true;
	}

	bool w_SporSensor::saveConfig(bool bExport)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutex);
		IF_F(!w_ModuleBase::saveConfig(false));
		m_pJ->update(m_config);
		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_SporSensor::link(InstanceMgr *pM)
	{
		IF_F(!w_ModuleBase::link(pM));
		string name;
		jKv(*m_pJ, "d_PCLFrameOut", name);
		m_pPCLout =
		    dynamic_cast<d_PCLFrame *>(static_cast<d_DataObjBase *>(pM->findDataObject(name)));
		IF_Le_F(!m_pPCLout, "d_PCLFrameOut not found: " + name);
		return true;
	}

	bool w_SporSensor::start(void)
	{
		NULL_F(m_pT);
		NULL_F(m_pPCLout);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_SporSensor::check(void)
	{
		NULL_F(m_pPCLout);
		return w_ModuleBase::check();
	}

	void w_SporSensor::console(void *pConsole)
	{
		if (!pConsole)
		{
			return;
		}
		w_ModuleBase::console(pConsole);
		std::lock_guard<std::recursive_mutex> lock(m_mutex);
		auto *console = static_cast<w_Console *>(pConsole);
		console->addMsg("SporSensor: " + string(m_opened ? "connected" : "disconnected") +
		                ", points: " + std::to_string(m_pointCount));
		if (!m_lastError.empty())
		{
			console->addMsg(m_lastError);
		}
	}

	void w_SporSensor::jsonCmd(const json &request, void *pJSONBase)
	{
		auto *transport = static_cast<w_JSONBase *>(pJSONBase);
		if (!transport || !request.is_object() || !request.contains("cmd") ||
		    !request["cmd"].is_string())
		{
			return;
		}
		const string cmd = request["cmd"];
		const std::set<string> commands = {
		    "getConfig", "setConfig", "saveConfig", "startAcquisition",
		    "stopAcquisition", "softwareTrigger", "resetSensorArea", "setMaximumFrameRate",
		    "readProject", "readModel"};
		if (!commands.count(cmd))
		{
			return;
		}
		json reply = {{"cmd", cmd}, {"module", getName()}, {"bSuccess", true}};
		if (request.contains("requestId"))
		{
			reply["requestId"] = request["requestId"];
		}
		{
			std::lock_guard<std::recursive_mutex> lock(m_mutex);
			try
			{
				if (cmd == "getConfig")
				{
					if (m_opened)
					{
						refreshDevice();
					}
					reply["actions"] = json::array({
					    {{"cmd", "startAcquisition"}, {"label", "Start acquisition"}},
					    {{"cmd", "stopAcquisition"}, {"label", "Stop acquisition"}},
					    {{"cmd", "softwareTrigger"}, {"label", "Software trigger"}},
					    {{"cmd", "resetSensorArea"}, {"label", "Reset sensor area"}},
					    {{"cmd", "setMaximumFrameRate"}, {"label", "Use maximum frame rate"}},
					    {{"cmd", "readProject"}, {"label", "Read sensor project"}}});
				}
				else if (cmd == "setConfig")
				{
					json errors;
					reply["bSuccess"] = applyConfig(request.value("config", json()), true, errors);
					reply["errors"] = errors;
					reply["pending"] = !m_opened;
				}
				else if (cmd == "saveConfig")
				{
					reply["bSuccess"] = saveConfig(true);
					if (!reply["bSuccess"].get<bool>())
					{
						reply["error"] = "Could not save the OpenKAI launch configuration";
					}
				}
				else
				{
					if (!m_opened)
					{
						throw std::runtime_error("Sensor is not connected");
					}
					if (cmd == "readProject")
					{
						reply["result"] = wireJson(m_settings->read_project());
					}
					else if (cmd == "readModel")
					{
						if (!request.contains("guid") || !request["guid"].is_string() ||
						    request["guid"].get<string>().size() != 36)
						{
							throw std::invalid_argument("readModel requires a model GUID");
						}
						reply["result"] = wireJson(
						    m_settings
						        ->read_model(request["guid"].get<string>(),
						                     request.value("deviceId", string()))
						        .json);
					}
					else if (cmd == "softwareTrigger")
					{
						m_control->software_trigger();
					}
					else if (cmd == "stopAcquisition")
					{
						m_wantAcquisition = false;
						m_control->stop();
						m_acquiring = false;
						m_stream.reset();
						if (m_pPCLout)
						{
							m_pPCLout->set({});
						}
					}
					else if (cmd == "startAcquisition")
					{
						// A stopped stream may contain old buffered profiles; use a
						// fresh subscriber before starting the next acquisition.
						m_wantAcquisition = true;
						m_control->stop();
						m_acquiring = false;
						m_stream.reset();
						connectStream();
						m_control->start();
						m_acquiring = true;
					}
					else
					{
						const bool resume = m_acquiring;
						m_control->stop();
						m_acquiring = false;
						m_stream.reset();
						try
						{
							if (cmd == "resetSensorArea")
							{
								m_control->reset_sensor_area();
								for (const char *key : {"areaXRangeMm", "areaZRangeMm",
								                        "areaXStartMm", "areaZStartMm"})
								{
									m_config[key] = nullptr;
								}
							}
							else if (cmd == "setMaximumFrameRate")
							{
								const auto rate = m_settings->set_maximum_frame_rate();
								m_config["frameRateHz"] = rate.frame_rate;
								m_config["scanRateHz"] = nullptr;
							}
							refreshDevice();
						}
						catch (...)
						{
							if (resume)
							{
								connectStream();
								m_control->start();
								m_acquiring = true;
							}
							throw;
						}
						if (resume)
						{
							connectStream();
							m_control->start();
							m_acquiring = true;
						}
					}
				}
			}
			catch (const std::exception &cause)
			{
				reply["bSuccess"] = false;
				reply["error"] = cause.what();
				m_lastError = cause.what();
				if (m_opened && ((!m_acquiring && m_wantAcquisition) ||
				     (m_control && !m_control->connected()) || (m_ui && !m_ui->connected())))
				{
					close();
					m_nextConnect =
					    getTns() +
					    static_cast<uint64_t>(m_config["reconnectMs"].get<int>()) * 1000000;
				}
			}
			reply["schema"] = controlSchema();
			reply["config"] = configValues();
			reply["deviceOpen"] = m_opened;
			reply["status"] = status();
			reply["device"] = m_device;
		}
		// Sending on the JSON command transport must not hold the acquisition lock.
		transport->sendJson(reply);
	}

	bool w_SporSensor::open(void)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutex);
		if (m_opened)
		{
			return true;
		}
		m_errors = json::object();
		try
		{
			spor::UiOptions ui;
			ui.address = m_config["address"].get<string>();
			ui.local_address = m_config["localAddress"].get<string>();
			ui.sensor_id = m_config["sensorId"].get<string>();
			ui.timeout = std::chrono::milliseconds(m_config["uiTimeoutMs"].get<int>());
			m_ui = std::make_unique<spor::UiClient>(ui);
			m_ui->connect();
			m_settings = std::make_unique<spor::SettingsClient>(*m_ui);
			auto server = m_config["ensureSdkServerEnabled"].get<bool>()
			                  ?
				m_settings->ensure_sdk_server_enabled().settings
			                  : m_settings->sdk_server_settings();
			if (!m_config["measurementOutputEnabled"].is_null())
			{
				try
				{
					server = m_settings
					             ->set_measurement_output(
					                 m_config["measurementOutputEnabled"].get<bool>())
					             .settings;
				}
				catch (const std::exception &cause)
				{
					m_errors["measurementOutputEnabled"] = cause.what();
				}
			}

			const bool discovered = m_config["useDiscoveredPorts"].get<bool>();
			spor::Options control;
			control.address = ui.address;
			control.control_port =
			    discovered ? server.control_port : m_config["controlPort"].get<uint16_t>();
			control.notification_port = discovered ? server.notification_port
			                                       : m_config["notificationPort"].get<uint16_t>();
			control.protocol_version = m_config["protocolVersion"].get<string>();
			control.timeout = std::chrono::milliseconds(m_config["timeoutMs"].get<int>());
			control.max_notification_bytes = m_config["maxNotificationBytes"].get<size_t>();
			m_control = std::make_unique<spor::ControlClient>(control);
			m_control->connect();
			m_control->stop();
			applyDeviceSettings();

			spor::StreamOptions stream;
			stream.address = control.address;
			stream.protocol_version = control.protocol_version;
			stream.timeout = std::chrono::milliseconds(m_config["streamTimeoutMs"].get<int>());
			stream.data_port = discovered ? server.data_port : m_config["dataPort"].get<uint16_t>();
			stream.publish_port = m_config["publishPort"].get<uint16_t>();
			stream.allow_unverified_compression =
			    m_config["allowUnverifiedCompression"].get<bool>();
			stream.limits.max_message_bytes = m_config["maxMessageBytes"].get<size_t>();
			stream.limits.max_frames_per_message = m_config["maxFramesPerMessage"].get<size_t>();
			stream.limits.max_lines_per_group = m_config["maxLinesPerGroup"].get<size_t>();
			stream.limits.max_points_per_line = m_config["maxPointsPerLine"].get<size_t>();
			stream.limits.max_points_per_message = m_config["maxPointsPerMessage"].get<size_t>();
			m_streamOptions = stream;
			connectStream();
			m_device["effectivePorts"] = {
			    {"control", control.control_port},
			    {"notification", control.notification_port},
			    {"data", stream.data_port},
			    {"publish", stream.publish_port ? stream.publish_port : stream.data_port - 3}};
			try
			{
				refreshDevice();
			}
			catch (const std::exception &cause)
			{
				m_errors["readback"] = cause.what();
			}
			if (m_wantAcquisition)
			{
				m_control->start();
				m_acquiring = true;
			}
			m_opened = true;
			m_lastError.clear();
			return true;
		}
		catch (const std::exception &cause)
		{
			m_lastError = cause.what();
			LOG_E("SporSensor connection failed: " + m_lastError);
			close();
			m_nextConnect =
			    getTns() + static_cast<uint64_t>(m_config["reconnectMs"].get<int>()) * 1000000;
			return false;
		}
	}

	void w_SporSensor::close(void)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutex);
		if (m_control && m_control->connected() && m_acquiring)
		{
			try
			{
				m_control->stop();
			}
			catch (const std::exception &cause)
			{
				LOG_E("SporSensor stop was not acknowledged: " + string(cause.what()));
			}
		}
		m_acquiring = false;
		m_opened = false;
		m_stream.reset();
		m_control.reset();
		m_settings.reset();
		m_ui.reset();
		if (m_pPCLout)
		{
			m_pPCLout->set({});
		}
	}

	json w_SporSensor::configValues(void) const
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutex);
		return m_config;
	}

	json w_SporSensor::controlSchema(void) const
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutex);
		json schema = sporSchema();
		for (auto &spec : schema)
		{
			const string key = spec["key"];
			if (m_device.contains("values") && m_device["values"].contains(key))
			{
				spec["current"] = m_device["values"][key];
			}
			if (m_device.contains("limits") && m_device["limits"].contains(key))
			{
				spec.update(m_device["limits"][key]);
			}
		}
		return schema;
	}

	bool w_SporSensor::applyConfig(const json &patch, bool device, json &errors)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutex);
		errors = json::object();
		if (!patch.is_object())
		{
			errors["config"] = "Expected a configuration object";
			return false;
		}
		json candidate = m_config;
		bool reconnect = false;
		for (auto it = patch.begin(); it != patch.end(); ++it)
		{
			bool known = false;
			for (const auto &spec : sporSchema())
			{
				if (spec["key"] != it.key())
				{
					continue;
				}
				known = true;
				try
				{
					validateValue(it.value(), spec);
					candidate[it.key()] = it.value();
					if (spec.value("restart", false) && (it.value() != m_config[it.key()] ||
					     (device && spec.value("nullable", false) && !it.value().is_null())))
					{
						reconnect = true;
					}
				}
				catch (const std::exception &cause)
				{
					errors[it.key()] = cause.what();
				}
				break;
			}
			if (!known)
			{
				errors[it.key()] = "Unknown SporSensor configuration key";
			}
		}
		int areaFields = 0;
		for (const char *key : {"areaXRangeMm", "areaZRangeMm", "areaXStartMm", "areaZStartMm"})
		{
			if (!candidate[key].is_null())
			{
				++areaFields;
			}
		}
		if (areaFields != 0 && areaFields != 4)
		{
			errors["areaXRangeMm"] = "Set all four sensor area fields, or preserve all four";
		}
		if (!candidate["frameRateHz"].is_null() && !candidate["scanRateHz"].is_null())
		{
			errors["frameRateHz"] =
			    "Use frameRateHz or scanRateHz; preserve the other rate setting";
		}
		if (!errors.empty())
		{
			return false;
		}
		const json before = m_config;
		m_config = std::move(candidate);
		if (patch.contains("autoStart"))
		{
			m_wantAcquisition = m_config["autoStart"].get<bool>();
		}
		if (!device || !reconnect)
		{
			return true;
		}
		if (!m_opened)
		{
			m_nextConnect = 0;
			return true;
		}
		close();
		const bool connected = open();
		errors = m_errors;
		// Keep failed settings out of subsequent saves/reconnects. Earlier
		// successful commands can have taken effect; SDK operations are not atomic.
		for (auto it = errors.begin(); it != errors.end(); ++it)
		{
			if (before.contains(it.key()))
			{
				m_config[it.key()] = before[it.key()];
			}
		}
		if (!connected)
		{
			errors["connection"] = m_lastError;
		}
		return connected && errors.empty();
	}

	void w_SporSensor::publishFrame(const spor::ProfileFrame &frame)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutex);
		if (!m_pPCLout)
		{
			return;
		}
		const uint64_t stamp = getTns(); // SDK timestamps have no documented time unit.
		const string side = m_config["profileSide"];
		const string colorMode = m_config["colorMode"];
		const size_t stride = m_config["pointStride"].get<size_t>();
		const auto &color = m_config["fallbackColor"];
		const Vector3f fallback(color[0].get<float>(), color[1].get<float>(),
		                        color[2].get<float>());
		const float yOffsetM = m_config["yOffsetM"].get<float>();
		vector<GEOMETRY_POINT> points;
		for (const auto &line : frame.lines)
		{
			if ((side == "top" && line.side != spor::ProfileSide::top) ||
			    (side == "bottom" && line.side != spor::ProfileSide::bottom))
			{
				continue;
			}
			for (size_t sampleIdx = 0; sampleIdx < line.points.size(); sampleIdx += stride)
			{
				const auto &sample = line.points[sampleIdx];
				if (!sample.valid || !std::isfinite(sample.x) || !std::isfinite(sample.z) ||
				    sample.x == spor::invalid_coordinate || sample.z == spor::invalid_coordinate)
				{
					continue;
				}
				GEOMETRY_POINT point;
				point.m_vP = Vector3f(static_cast<float>(sample.x * 0.001), yOffsetM,
				                      static_cast<float>(sample.z * 0.001));
				if (!point.m_vP.allFinite())
				{
					continue;
				}
				point.m_vC = fallback;
				if (colorMode == "brightness" && line.has_brightness &&
				    sampleIdx < line.brightness.size())
				{
					point.m_vC =
					    Vector3f::Constant(static_cast<float>(line.brightness[sampleIdx]) / 255.0f);
				}
				point.m_tStamp = stamp;
				points.push_back(point);
			}
		}
		m_pPCLout->set(points, stamp);
		++m_frameCount;
		m_frameId = frame.frame_id;
		m_rawTimestamp = frame.timestamp;
		m_encoder = frame.encoder;
		m_pointCount = points.size();
		m_lastError.clear();
	}

	void w_SporSensor::update(void)
	{
		while (m_pT->bRun())
		{
			std::shared_ptr<spor::ProfileStream> stream;
			{
				std::lock_guard<std::recursive_mutex> lock(m_mutex);
				if (!m_opened)
				{
					if (getTns() >= m_nextConnect)
					{
						open();
					}
				}
				else if (m_acquiring && m_config["scanMode"] != 0)
				{
					stream = m_stream;
				}
			}
			if (!stream)
			{
				m_pT->autoFPS();
				continue;
			}
			// Receive already waits for the sensor. Avoid a second FPS limit
			// here, which would create an ever-growing TCP backlog.
			m_pT->skipSleep();
			m_pT->autoFPS();
			try
			{
				const auto frames = stream->receive();
				std::lock_guard<std::recursive_mutex> lock(m_mutex);
				if (m_stream == stream && m_opened && m_acquiring)
				{
					for (const auto &frame : frames)
					{
						publishFrame(frame);
					}
				}
			}
			catch (const std::exception &cause)
			{
				std::lock_guard<std::recursive_mutex> lock(m_mutex);
				if (m_stream != stream || !m_opened || !m_acquiring)
				{
					continue;
				}
				m_lastError = cause.what();
				if (m_pPCLout)
				{
					m_pPCLout->set({});
				}
				// Idle triggered acquisition is normal. The SDK closes a
				// timed-out stream, so replace only that subscriber and leave
				// native/UI channels and acquisition running.
				if (m_lastError.find("timed out") != string::npos)
				{
					try
					{
						connectStream();
						continue;
					}
					catch (const std::exception &reconnect)
					{
						m_lastError = reconnect.what();
					}
				}
				LOG_E("SporSensor profile stream: " + m_lastError);
				close();
				m_nextConnect =
				    getTns() + static_cast<uint64_t>(m_config["reconnectMs"].get<int>()) * 1000000;
			}
		}
		close();
	}

	void w_SporSensor::applyDeviceSettings(void)
	{
		applySetting(
		    m_config, m_errors, {"scanMode"},
		    [this]
		    {
			    m_control->set_scan_mode(m_config["scanMode"].get<int>());
		    });
		applySetting(
		    m_config, m_errors,
		    {"areaXRangeMm", "areaZRangeMm", "areaXStartMm", "areaZStartMm"},
		    [this]
		    {
			    m_control->set_sensor_area({m_config["areaXRangeMm"].get<double>(),
			                                m_config["areaZRangeMm"].get<double>(),
			                                m_config["areaXStartMm"].get<double>(),
			                                m_config["areaZStartMm"].get<double>()});
		    });
		// Intensity can change exposure parameters and the maximum trigger rate.
		applySetting(
		    m_config, m_errors, {"brightnessEnabled"},
		    [this]
		    {
			    m_settings->set_brightness_enabled(m_config["brightnessEnabled"].get<bool>());
		    });
		applySetting(
		    m_config, m_errors, {"exposureUs"},
		    [this]
		    {
			    m_control->set_exposure_us(m_config["exposureUs"].get<uint32_t>());
		    });
		applySetting(
		    m_config, m_errors, {"laserTimingMode"},
		    [this]
		    {
			    m_settings->set_laser_timing_mode(
			        static_cast<spor::LaserTimingMode>(m_config["laserTimingMode"].get<int>()));
		    });
		applySetting(
		    m_config, m_errors, {"laserPower"},
		    [this]
		    {
			    m_settings->set_laser_power(m_config["laserPower"].get<double>());
		    });
		applySetting(
		    m_config, m_errors, {"laserState"},
		    [this]
		    {
			    m_control->set_laser_state(m_config["laserState"].get<int>());
		    });
		applySetting(
		    m_config, m_errors, {"triggerMode"},
		    [this]
		    {
			    m_settings->set_trigger_mode(
			        static_cast<spor::TriggerMode>(m_config["triggerMode"].get<int>()));
		    });
		applySetting(
		    m_config, m_errors, {"externalTrigger"},
		    [this]
		    {
			    m_control->set_external_trigger(m_config["externalTrigger"].get<bool>());
		    });
		applySetting(
		    m_config, m_errors, {"scanRateHz"},
		    [this]
		    {
			    m_control->set_scan_rate(m_config["scanRateHz"].get<float>());
		    });
		applySetting(
		    m_config, m_errors, {"frameRateHz"},
		    [this]
		    {
			    m_settings->set_frame_rate(m_config["frameRateHz"].get<double>());
		    });
		applySetting(
		    m_config, m_errors,
		    {"transformXmm", "transformYmm", "transformZmm",
		     "transformXdeg", "transformYdeg", "transformZdeg"},
		    [this]
		    {
			    applyTransformation(m_config, m_settings);
		    });
		constexpr const char *kFilterNames[] = {"Gap", "Median", "Smoothing", "Decimation"};
		const spor::FilterKind kinds[] = {spor::FilterKind::GapFilling, spor::FilterKind::Median,
		    spor::FilterKind::Smoothing, spor::FilterKind::Decimation};
		for (size_t kind = 0; kind < 4; ++kind)
		{
			for (int axis = 0; axis < 2; ++axis)
			{
				const string prefix = string("filter") + kFilterNames[kind] + (axis ? "Y" : "X");
				const string enabled = prefix + "Enabled";
				const string amount = prefix + "Amount";
				applySetting(
				    m_config, m_errors, {enabled, amount},
				    [&axis, this, &kinds, &kind, &enabled, &amount]
				    {
					    applyFilter(m_config, m_settings, axis, kinds[kind], enabled, amount);
				    });
			}
		}
	}

	void w_SporSensor::refreshDevice(void)
	{
		const auto project = m_settings->read_project();
		const json raw = wireJson(project);
		m_device["sdkServer"] = raw.value("sdk_server_state", json::object());
		const string active = raw.at("cur_job")
		                          .at("scan_setting")
		                          .at("sensor_group")
		                          .at("active_device")
		                          .get<string>();
		m_device["activeDeviceId"] = active;
		m_device["models"] = json::array();
		for (const auto &model : spor::SettingsClient::models_from_project(project))
		{
			m_device["models"].push_back({{"guid", model.guid},
			                              {"deviceId", model.device_id},
			                              {"model", wireJson(model.json)}});
		}
		m_device["values"] = json::object();
		m_device["limits"] = json::object();
		m_device["readbackErrors"] = json::object();
		// Read the same indexed parameter models as SettingsClient, from one
		// consistent project snapshot. Raw models remain available for inspection.
		inspectSetting(
		    m_device, "laser",
		    [this, &active]
		    {
			    const auto modelValues = findModel(
			        m_device, active, spor::SettingsClient::laser_model_guid);
			    recordParameter(m_device, "laserTimingMode", modelChild(modelValues, 0));
			    recordParameter(m_device, "laserEnable", modelChild(modelValues, 1));
			    recordParameter(m_device, "laserPower", modelChild(modelValues, 2));
		    });
		inspectSetting(
		    m_device, "brightness",
		    [this, &active]
		    {
			    recordParameter(m_device, "brightnessEnabled", findModel(
			        m_device, active, spor::SettingsClient::brightness_model_guid));
		    });
		inspectSetting(
		    m_device, "trigger",
		    [this, &active]
		    {
			    readTrigger(m_device, active);
		    });
		inspectSetting(
		    m_device, "transformation",
		    [this, &active]
		    {
			    const auto modelValues = findModel(
			        m_device, active, spor::SettingsClient::transformation_model_guid);
			    for (int i = 0; i < 6; ++i)
			    {
				    recordParameter(m_device, kTransformKeys[i], modelChild(modelValues, i));
			    }
		    });
		constexpr const char *kFilterNames[] = {"Gap", "Median", "Smoothing", "Decimation"};
		const spor::FilterKind kinds[] = {spor::FilterKind::GapFilling, spor::FilterKind::Median,
		    spor::FilterKind::Smoothing, spor::FilterKind::Decimation};
		for (size_t kind = 0; kind < 4; ++kind)
		{
			for (int axis = 0; axis < 2; ++axis)
			{
				const string prefix = string("filter") + kFilterNames[kind] + (axis ? "Y" : "X");
				inspectSetting(
				    m_device, prefix,
				    [this, &active, &kinds, &kind, &axis, &prefix]
				    {
					    const auto modelValues = findModel(
					        m_device, active,
					        spor::SettingsClient::filter_model_guid(
					            kinds[kind], axis ? spor::FilterAxis::Y : spor::FilterAxis::X));
					    recordParameter(m_device, prefix + "Enabled", modelChild(modelValues, 0));
					    recordParameter(m_device, prefix + "Amount", modelChild(modelValues, 1));
				    });
			}
		}
		inspectSetting(
		    m_device, "measurementOutputEnabled",
		    [this]
		    {
			    m_device["values"]["measurementOutputEnabled"] =
			        m_device["sdkServer"].at("data_opt_setting").at("enable_measure_block_data");
		    });
		m_device["readbackTimestampNs"] = getTns();
	}

	void w_SporSensor::connectStream(void)
	{
		auto stream = std::make_shared<spor::ProfileStream>(m_streamOptions);
		stream->connect();
		m_stream = std::move(stream);
	}

	json w_SporSensor::status(void) const
	{
		return {{"connected", m_opened}, {"acquiring", m_acquiring}, {"frameCount", m_frameCount},
		        {"frameId", m_frameId}, {"rawTimestamp", m_rawTimestamp}, {"encoder", m_encoder},
		        {"pointCount", m_pointCount}, {"lastError", m_lastError}, {"errors", m_errors}};
	}
}
