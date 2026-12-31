// w_Scepter.cpp
// Created on: Feb 13, 2023
// Author: yankai

#include "w_Scepter.h"
#include "../../Instance/JsonOrder.h"

#include <cmath>
#include <set>
#include <type_traits>
#include <arpa/inet.h>

namespace kai
{
	namespace
	{

		// One field list drives JSON persistence, validation and the browser schema.
		// Function pointers (hot-plug callback/user data) stay in C++ only.
		template <typename F>
		void visitScControls(ScCtrl &control, F visitor)
		{
			const char *ip = reinterpret_cast<const char *>(control.m_timeSync.ip);
			string ntpIP(ip, strnlen(ip, sizeof(control.m_timeSync.ip)));
			visitor("scScanTime", control.m_tScan, "Streams and point cloud");
			visitor("scPixelFormat", control.m_pixelFormat, "Streams and point cloud");
			visitor("scFrameRate", control.m_frameRate, "Streams and point cloud");
			visitor("scToFWidth", control.m_resolutionToF.width, "Streams and point cloud");
			visitor("scToFHeight", control.m_resolutionToF.height, "Streams and point cloud");
			visitor("scColorWidth", control.m_resolutionRGB.width, "Streams and point cloud");
			visitor("scColorHeight", control.m_resolutionRGB.height, "Streams and point cloud");
			visitor("scTransformColorToDepth", control.m_bTransformRGBToDepth,
			        "Streams and point cloud");
			visitor("scTransformDepthToColor", control.m_bTransformDepthToRGB,
			        "Streams and point cloud");
			visitor("scWorkMode", control.m_workMode, "Trigger");
			visitor("scSoftwareTriggerFrameCount", control.m_softwareTriggerFrameCount, "Trigger");
			visitor("scHWTriggerWidth", control.m_hwTrigger.width, "Trigger");
			visitor("scHWTriggerInterval", control.m_hwTrigger.interval, "Trigger");
			visitor("scHWTriggerPolarity", control.m_hwTrigger.polarity, "Trigger");
			visitor("scAutoExposureToF", control.m_bAutoExposureToF, "ToF exposure");
			visitor("scExposureTimeToF", control.m_tExposureToF, "ToF exposure");
			visitor("scHDR", control.m_bHDR, "ToF exposure");
			visitor("scHDRExposureTimes", control.m_tExposureHDR, "ToF exposure");
			visitor("scWDR", control.m_bWDR, "ToF exposure");
			visitor("scWDRExposureTimes", control.m_tExposureWDR, "ToF exposure");
			visitor("scAutoExposureRGB", control.m_bAutoExposureRGB, "Color");
			visitor("scExposureTimeRGB", control.m_tExposureRGB, "Color");
			visitor("scColorGain", control.m_gainRGB, "Color");
			visitor("scColorAECMaxExposureTime", control.m_tAECMaxExposureRGB, "Color");
			visitor("scColorAECROIX", control.m_aecROIRGBOrigin.x, "Color");
			visitor("scColorAECROIY", control.m_aecROIRGBOrigin.y, "Color");
			visitor("scColorAECROIWidth", control.m_aecROIRGBSize.width, "Color");
			visitor("scColorAECROIHeight", control.m_aecROIRGBSize.height, "Color");
			visitor("scTimeFilterEnabled", control.m_timeFilter.enable, "Filters and IR");
			visitor("scTimeFilterThreshold", control.m_timeFilter.threshold, "Filters and IR");
			visitor("scConfidenceFilterEnabled", control.m_confidenceFilter.enable,
			        "Filters and IR");
			visitor("scConfidenceFilterThreshold", control.m_confidenceFilter.threshold,
			        "Filters and IR");
			visitor("scFlyingPixelFilterEnabled", control.m_flyingPixelFilter.enable,
			        "Filters and IR");
			visitor("scFlyingPixelFilterThreshold", control.m_flyingPixelFilter.threshold,
			        "Filters and IR");
			visitor("scFillHoleEnabled", control.m_bFillHole, "Filters and IR");
			visitor("scSpatialFilterEnabled", control.m_bSpatialFilter, "Filters and IR");
			visitor("scIRGMMGain", control.m_irGMMGain, "Filters and IR");
			visitor("scIRGMMCorrectionEnabled", control.m_irGMMCorrection.enable, "Filters and IR");
			visitor("scIRGMMCorrectionThreshold", control.m_irGMMCorrection.threshold,
			        "Filters and IR");
			visitor("scDHCPEnabled", control.m_bDHCP, "Network and time");
			visitor("scDeviceIPAddr", control.m_deviceIPAddr, "Network and time");
			visitor("scDeviceSubnetMask", control.m_deviceSubnetMask, "Network and time");
			visitor("scTimeSyncMode", control.m_timeSync.flag, "Network and time");
			visitor("scNTPServerIP", ntpIP, "Network and time");
			visitor("scAIModuleEnabled", control.m_bAIModule, "AI module");
			visitor("scAIModuleWorkMode", control.m_aiWorkMode, "AI module");
			visitor("scAIModuleParams", control.m_aiParams, "AI module");
			visitor("scAIModuleInputFrames", control.m_aiInputFrames, "AI module");
			visitor("scAIModulePreviewFrames", control.m_aiPreviewFrames, "AI module");
			visitor("scParamsJsonFile", control.m_paramsJsonFile, "SDK preset");
			memset(control.m_timeSync.ip, 0, sizeof(control.m_timeSync.ip));
			memcpy(control.m_timeSync.ip, ntpIP.data(),
			       std::min(ntpIP.size(), sizeof(control.m_timeSync.ip) - 1));
		}

		template <typename T>
		json scFieldSpec(const char *key, const T &, const char *category)
		{
			json spec = {{"key", key}, {"category", category}};
			if constexpr (std::is_same_v<T, bool>)
			{
				spec["type"] = "bool";
			}
			else if constexpr (std::is_integral_v<T> || std::is_enum_v<T>)
			{
				spec["type"] = "int";
				spec["min"] = 0;
				if constexpr (std::is_enum_v<T>)
				{
					spec["max"] = 2;
				}
				else
				{
					spec["max"] = std::numeric_limits<T>::max();
				}
			}
			else if constexpr (std::is_floating_point_v<T>)
			{
				spec["type"] = "float";
				spec["min"] = 0.000001;
				spec["max"] = std::numeric_limits<T>::max();
			}
			else if constexpr (std::is_same_v<T, string>)
			{
				spec["type"] = "string";
			}
			else
			{
				spec["type"] = "pairs";
			}
			const string controlKey(key);
			if (controlKey == "scTimeFilterThreshold")
			{
				spec["min"] = 1;
				spec["max"] = 6;
			}
			if (controlKey == "scConfidenceFilterThreshold" ||
			    controlKey == "scIRGMMCorrectionThreshold")
			{
				spec["min"] = 1;
				spec["max"] = 100;
			}
			if (controlKey == "scFlyingPixelFilterThreshold")
			{
				spec["min"] = 1;
				spec["max"] = 16;
			}
			if (controlKey == "scSoftwareTriggerFrameCount")
			{
				spec["min"] = 1;
				spec["max"] = 10;
			}
			if (controlKey == "scHWTriggerPolarity")
			{
				spec["max"] = 1;
			}
			if (controlKey == "scTimeSyncMode")
			{
				spec["max"] = 2;
			}
			if (controlKey == "scPixelFormat")
			{
				spec["min"] = 3;
				spec["max"] = 6;
				spec["hint"] = "3: RGB JPEG, 4: BGR JPEG, 5: RGB, 6: BGR";
			}
			if (controlKey == "scWorkMode")
			{
				spec["hint"] = "0: active, 1: hardware trigger, 2: software trigger";
			}
			if (controlKey == "scAIModuleWorkMode")
			{
				spec["hint"] = "0: continuous, 1: single run, 2: single report";
			}
			if (controlKey == "scTimeSyncMode")
			{
				spec["hint"] = "0: off, 1: NTP, 2: PTP";
			}
			if (controlKey == "scFrameRate" || controlKey == "scScanTime" ||
			    controlKey.find("ExposureTime") != string::npos ||
			    controlKey == "scToFWidth" ||
			    controlKey == "scToFHeight" || controlKey == "scColorWidth" ||
			    controlKey == "scColorHeight" ||
			    controlKey == "scColorAECROIWidth" || controlKey == "scColorAECROIHeight")
			{
				spec["min"] = 1;
			}
			if (controlKey == "scDeviceIPAddr" || controlKey == "scDeviceSubnetMask" ||
			    controlKey == "scNTPServerIP")
			{
				spec["maxLength"] = 15;
			}
			if (controlKey == "scParamsJsonFile")
			{
				spec["hint"] =
				    "Optional SDK preset path on the backend; applied before explicit controls.";
			}
			if (controlKey == "scHDRExposureTimes" || controlKey == "scWDRExposureTimes")
			{
				spec["example"] = json::array({json::array({0, 4000}), json::array({1, 1000})});
				spec["hint"] = "JSON pairs [frame index, exposure in microseconds].";
			}
			if (controlKey == "scAIModuleParams")
			{
				spec["example"] = json::array({json::array({0, json::array({1, 2})})});
				spec["hint"] = "JSON pairs [parameter ID, byte array]; IDs depend on the camera.";
			}
			if (controlKey == "scAIModuleInputFrames" || controlKey == "scAIModulePreviewFrames")
			{
				spec["example"] = json::array({json::array({0, true})});
				spec["hint"] =
				    "JSON pairs [frame type, enabled]. Types: 0 depth, 1 IR, 3 color, 4 aligned color, 5 aligned depth.";
			}
			if (controlKey == "scFrameRate" || controlKey == "scWorkMode" ||
			    controlKey == "scPixelFormat" ||
			    controlKey == "scToFWidth" ||
			    controlKey == "scToFHeight" || controlKey == "scColorWidth" ||
			    controlKey == "scColorHeight" ||
			    controlKey == "scTransformColorToDepth" ||
			    controlKey == "scTransformDepthToColor" || controlKey == "scParamsJsonFile")
			{
				spec["restart"] = true;
			}
			return spec;
		}

		bool scInteger(const json &value, double low, double high)
		{
			return value.is_number_integer() && value.get<double>() >= low &&
			       value.get<double>() <= high;
		}

		static uint32_t moduleIndexLimit(bool bytes, bool frames)
		{
			if (bytes)
			{
				return UINT32_MAX;
			}
			return frames ? 5 : UINT8_MAX;
		}

		void validateScValue(const json &settingValue, const json &spec)
		{
			const string type = spec["type"];
			const string key = spec["key"];
			bool valid = false;
			if (type == "bool")
			{
				valid = settingValue.is_boolean();
			}
			else if (type == "int")
			{
				valid =
				    scInteger(settingValue, spec["min"].get<double>(), spec["max"].get<double>());
			}
			else if (type == "float")
			{
				valid = settingValue.is_number() && std::isfinite(settingValue.get<double>()) &&
				        settingValue >= spec["min"] &&
				        settingValue <= spec["max"];
			}
			else if (type == "string")
			{
				valid = settingValue.is_string();
				if (valid)
				{
					const auto &text = settingValue.get_ref<const string &>();
					valid = text.find('\0') == string::npos &&
					        text.size() <= spec.value("maxLength", static_cast<size_t>(4096));
					if (valid && spec.contains("maxLength") && !text.empty())
					{
						struct in_addr address;
						valid = inet_pton(AF_INET, text.c_str(), &address) == 1;
					}
				}
			}
			else if (type == "pairs")
			{
				valid = settingValue.is_array();
				std::set<uint32_t> seen;
				if (valid)
				{
					for (const auto &pair : settingValue)
					{
						const bool bytes = key == "scAIModuleParams";
						const bool frames =
						    key == "scAIModuleInputFrames" || key == "scAIModulePreviewFrames";
						if (!pair.is_array() || pair.size() != 2 ||
						    !scInteger(pair[0], 0,
						               moduleIndexLimit(bytes, frames)))
						{
							valid = false;
							break;
						}
						const uint32_t index = pair[0].get<uint32_t>();
						if (!seen.insert(index).second || (frames && index == 2))
						{
							valid = false;
							break;
						}
						if (bytes)
						{
							if (!pair[1].is_array() || pair[1].size() > UINT16_MAX)
							{
								valid = false;
								break;
							}
							for (const auto &byte : pair[1])
							{
								if (!scInteger(byte, 0, UINT8_MAX))
								{
									valid = false;
								}
							}
						}
						else if (frames ? !pair[1].is_boolean() : !scInteger(pair[1], 1, INT32_MAX))
						{
							valid = false;
						}
					}
				}
			}
			if (!valid)
			{
				throw std::invalid_argument("Invalid value for " + key);
			}
		}

		bool copyScFrame(const ScFrame &frame, Mat &image)
		{
			IF_F(!frame.pFrameData || !frame.width || !frame.height);

			int type;
			switch (frame.pixelFormat)
			{
			case SC_PIXEL_FORMAT_DEPTH_MM16:
				type = CV_16UC1;
				break;
			case SC_PIXEL_FORMAT_GRAY_8:
				type = CV_8UC1;
				break;
			case SC_PIXEL_FORMAT_BGR_888:
			case SC_PIXEL_FORMAT_BGR_888_JPEG:
			case SC_PIXEL_FORMAT_RGB_888:
			case SC_PIXEL_FORMAT_RGB_888_JPEG:
				type = CV_8UC3;
				break;
			default:
				return false;
			}
			IF_F(frame.dataLen <
			     static_cast<size_t>(frame.width) * frame.height * CV_ELEM_SIZE(type));

			Mat view(frame.height, frame.width, type, frame.pFrameData);
			if (frame.pixelFormat == SC_PIXEL_FORMAT_RGB_888 ||
			    frame.pixelFormat == SC_PIXEL_FORMAT_RGB_888_JPEG)
			{
				cv::cvtColor(view, image, cv::COLOR_RGB2BGR);
			}
			else
			{
				view.copyTo(image);
			}

			// Scepter marks invalid depth with both 0 and 65535. Exposing the
			// latter as a distance destroys min/max depth-preview contrast.
			if (frame.pixelFormat == SC_PIXEL_FORMAT_DEPTH_MM16)
			{
				image.setTo(0, image == UINT16_MAX);
			}
			return true;
		}

		void selectDependentControls(const json &changed, json &selectedKeys, const char *trigger,
		                             std::initializer_list<const char *> keys)
		{
			if (changed.contains(trigger))
			{
				for (const char *key : keys)
				{
					selectedKeys[key] = true;
				}
			}
		}

		template <class T>
		void restoreFailedControl(const std::initializer_list<const char *> &keys,
		                          const json &before, const char *key, T &value)
		{
			for (const char *failed : keys)
			{
				if (string(key) == failed)
				{
					value = before[key].get<std::decay_t<decltype(value)>>();
				}
			}
		}

		template <class Setter>
		void applyControl(bool all, const json &selectedKeys, json &errors, ScCtrl &controls,
		                  const json &before, std::initializer_list<const char *> &keys,
		                  bool active, Setter &setter)
		{
			bool selected = all;
			for (const char *key : keys)
			{
				selected |= selectedKeys.contains(key);
			}
			if (!selected || !active || setter())
			{
				return;
			}
			for (const char *key : keys)
			{
				errors[key] = "Device rejected this value or does not support this control";
			}
			visitScControls(controls,
			                [&keys, &before](const char *key, auto &value, const char *)
			                {
				                restoreFailedControl(keys, before, key, value);
			                });
		}

		template <class Stored, class Entries, class Setter>
		void applyIndexedControls(bool all, const json &selectedKeys, const json &before,
		                          json &errors, const char *key, bool active, Stored &stored,
		                          const Entries &entries, Setter &setter)
		{
			if ((!all && !selectedKeys.contains(key)) || !active)
			{
				return;
			}
			const auto previous = before[key].get<std::decay_t<decltype(stored)>>();
			for (const auto &entry : entries)
			{
				if (setter(entry.first, entry.second))
				{
					continue;
				}
				errors[key] = "Device rejected one or more indexed values";
				const auto old = previous.find(entry.first);
				if (old == previous.end())
				{
					stored.erase(entry.first);
				}
				else
				{
					stored[entry.first] = old->second;
				}
			}
		}

		struct ControlApplier
		{
			template <class Setter>
			void operator()(std::initializer_list<const char *> keys, bool active,
			                Setter setter) const
			{
				applyControl(m_all, m_selectedKeys, m_errors, m_controls, m_before, keys,
				             active, setter);
			}

			// Retain successful entries when the device rejects individual indices.
			template <class Stored, class Entries, class Setter>
			void entries(const char *key, bool active, Stored &stored, const Entries &values,
			             Setter setter) const
			{
				applyIndexedControls(m_all, m_selectedKeys, m_before, m_errors, key, active,
				                     stored, values, setter);
			}

			const bool &m_all;
			const json &m_selectedKeys;
			json &m_errors;
			ScCtrl &m_controls;
			const json &m_before;
		};
	}

	w_Scepter::w_Scepter()
	{
		m_vRangeD = {0.0f, 5.0f};
		m_dScale = 0.001f; // SDK depth is in millimeters; measurements use meters.
	}

	w_Scepter::~w_Scepter()
	{
		if (m_pT)
		{
			m_pT->join();
		}
		if (m_pTpp)
		{
			m_pTpp->join();
		}
		close();
		if (m_bScInitialized)
		{
			scShutdown();
		}
	}

	bool w_Scepter::loadConfig(void)
	{
		IF_F(!w_RGBDBase::loadConfig());
		const json &config = *m_pJ;

		json startup = json::object();
		for (const auto &spec : controlSchema())
		{
			const string key = spec["key"];
			auto it = config.find(key);
			if (it != config.end())
			{
				startup[key] = *it;
			}
		}

		// Explicit sc options take precedence over the common RGBD settings.
		if (const json *pJthread = jK(config, "thread"))
		{
			jKv(*pJthread, "fps", m_scCtrl.m_frameRate);
		}
		m_scCtrl.m_resolutionToF = {static_cast<uint16_t>(m_vSizeD.x()),
		                            static_cast<uint16_t>(m_vSizeD.y())};
		if (!config.contains("vSizeD"))
		{
			m_scCtrl.m_resolutionToF = {640, 480};
		}
		m_scCtrl.m_resolutionRGB = {static_cast<uint16_t>(m_vSizeRGB.x()),
		                            static_cast<uint16_t>(m_vSizeRGB.y())};
		m_scCtrl.m_aecROIRGBSize = m_scCtrl.m_resolutionRGB;
		m_scCtrl.m_bTransformRGBToDepth = m_btRGB;
		m_scCtrl.m_bTransformDepthToRGB = m_btDepth;
		if (!startup.contains("scFrameRate"))
		{
			startup["scFrameRate"] = m_scCtrl.m_frameRate;
		}
		json errors;
		if (!applyConfig(startup, false, errors))
		{
			LOG_E(errors.dump());
			return false;
		}

		DEL(m_pTpp);
		m_pTpp = createThread(jK(*m_pJ, "threadPP"), "threadPP");
		NULL_F(m_pTpp);

		return true;
	}

	bool w_Scepter::link(InstanceMgr *pM)
	{
		IF_F(!w_RGBDBase::link(pM) || !m_pTpp);

		return true;
	}

	bool w_Scepter::start(void)
	{
		NULL_F(m_pT);
		NULL_F(m_pTpp);

		IF_F(!m_pT->startThread(getUpdate, this));
		return m_pTpp->startThread(getTPP, this);
	}

	bool w_Scepter::check(void)
	{
		return this->w_RGBDBase::check();
	}

	void w_Scepter::jsonCmd(const json &request, void *pJSONBase)
	{
		auto *transport = static_cast<w_JSONBase *>(pJSONBase);
		if (!transport || !request.is_object() || !request.contains("cmd") ||
		    !request["cmd"].is_string())
		{
			return;
		}

		const string cmd = request["cmd"].get<string>();
		if (cmd != "getConfig" && cmd != "setConfig" && cmd != "saveConfig")
		{
			return;
		}

		json reply = {{"cmd", cmd}, {"module", getName()}, {"bSuccess", true}};

		if (request.contains("requestId"))
		{
			reply["requestId"] = request["requestId"];
		}
		{
			auto lock = lockScForWork();
			try
			{
				if (cmd == "setConfig")
				{
					json errors;
					reply["bSuccess"] = applyConfig(request.value("config", json()), true, errors);
					reply["errors"] = errors;
				}
				else if (cmd == "saveConfig")
				{
					reply["bSuccess"] = saveConfig(true);
					if (!reply["bSuccess"].get<bool>())
					{
						reply["error"] = "Could not save the launch configuration";
					}
				}
				if (cmd == "getConfig")
				{
					reply["schema"] = controlSchema();
				}
			}
			catch (const std::exception &cause)
			{
				reply["bSuccess"] = false;
				reply["error"] = cause.what();
			}
			reply["config"] = configValues();
			reply["deviceOpen"] = m_bOpened;
		}

		// Sending may block; never hold up capture on the command transport.
		const JsonOrder order(reply, JsonOrder::Reply::Sensor);
		transport->sendJson(reply);
	}

	bool w_Scepter::saveConfig(bool bExport)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		IF_F(!w_RGBDBase::saveConfig(false));

		m_pJ->update(configValues());

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_Scepter::open(void)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		OPENKAI_RETURN_IF(m_bOpened, true);

		if (m_scCtrl.m_hotPlugCallback)
		{
			setHotPlugStatusCallback(m_scCtrl.m_hotPlugCallback, m_scCtrl.m_pHotPlugUserData);
		}

		m_nDevice = 0;
		ScStatus status = scGetDeviceCount(&m_nDevice, m_scCtrl.m_tScan);
		if (status != ScStatus::SC_OK)
		{
			LOG_E("ScGetDeviceCount failed");
			return false;
		}

		LOG_I("Get device count: " + i2str(m_nDevice));
		IF_F(m_nDevice == 0);

		delete[] m_pScDevListInfo;
		m_pScDevListInfo = new ScDeviceInfo[m_nDevice];
		status = scGetDeviceInfoList(m_nDevice, m_pScDevListInfo);
		if (status != ScStatus::SC_OK)
		{
			LOG_E("GetDeviceListInfo failed:" + i2str(status));
			return false;
		}

		m_scDevHandle = 0;
		if (m_devURI.empty())
		{
			m_devURI = string(m_pScDevListInfo[0].ip);
		}

		LOG_I("Device URI: " + m_devURI);

		status = scOpenDeviceByIP(m_devURI.c_str(), &m_scDevHandle);
		if (status != ScStatus::SC_OK)
		{
			LOG_E("OpenDevice failed");
			return false;
		}

		json errors = json::object();
		applyScControls(m_scCtrl, json::object(), true, errors);
		// Some cameras lack optional controls; keep capture usable and report
		// unsupported settings when those controls are edited through JSON commands.
		if (!errors.empty())
		{
			LOG_I("Scepter controls: " + errors.dump());
		}

		// Read calibration after applying the resolution settings.
		status = scGetSensorIntrinsicParameters(m_scDevHandle, SC_TOF_SENSOR, &m_scCamParams);
		std::cout << "Get scGetSensorIntrinsicParameters status: " << status << std::endl;
		std::cout << "ToF Sensor Intinsic: " << std::endl;
		std::cout << "Fx: " << m_scCamParams.fx << std::endl;
		std::cout << "Cx: " << m_scCamParams.cx << std::endl;
		std::cout << "Fy: " << m_scCamParams.fy << std::endl;
		std::cout << "Cy: " << m_scCamParams.cy << std::endl;
		std::cout << "ToF Sensor Distortion Coefficient: " << std::endl;
		std::cout << "K1: " << m_scCamParams.k1 << std::endl;
		std::cout << "K2: " << m_scCamParams.k2 << std::endl;
		std::cout << "P1: " << m_scCamParams.p1 << std::endl;
		std::cout << "P2: " << m_scCamParams.p2 << std::endl;
		std::cout << "K3: " << m_scCamParams.k3 << std::endl;
		std::cout << "K4: " << m_scCamParams.k4 << std::endl;
		std::cout << "K5: " << m_scCamParams.k5 << std::endl;
		std::cout << "K6: " << m_scCamParams.k6 << std::endl;

		constexpr int kFirmwareBufferBytes = 64;
		char fw[kFirmwareBufferBytes] = {0};
		scGetFirmwareVersion(m_scDevHandle, fw, kFirmwareBufferBytes);
		LOG_I("fw  ==  " + string(fw));
		LOG_I("sn  ==  " + string(m_pScDevListInfo[0].serialNumber));

		status = scStartStream(m_scDevHandle);
		if (status != SC_OK)
		{
			LOG_E("StartStream failed: " + i2str(status));
			scCloseDevice(&m_scDevHandle);
			m_scDevHandle = 0;
			return false;
		}

		int width = m_vSizeD.x();
		int height = m_vSizeD.y();
		if (scGetToFResolution(m_scDevHandle, &width, &height) == SC_OK)
		{
			m_vSizeD = Vector2i(width, height);
		}

		m_tFrameInterval = 2 * 1000 / m_scCtrl.m_frameRate;
		m_bOpened = true;
		return true;
	}

	void w_Scepter::close(void)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_bOpened = false;
		clearScFrames();

		if (m_scDevHandle)
		{
			scStopStream(m_scDevHandle);
			ScStatus status = scCloseDevice(&m_scDevHandle);
			m_scDevHandle = 0;
			LOG_I("CloseDevice status: " + i2str(status));
		}

		delete[] m_pScDevListInfo;
		m_pScDevListInfo = nullptr;
	}

	ScCtrl w_Scepter::getCamCtrl(void)
	{
		return m_scCtrl;
	}

	bool w_Scepter::setCamCtrl(const ScCtrl &camCtrl)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		ScCtrl candidate = camCtrl;
		json patch = json::object();
		json errors;
		visitScControls(candidate,
		                [&patch](const char *key, auto &value, const char *)
		                {
			                patch[key] = value;
		                });
		IF_F(!applyConfig(patch, m_bOpened, errors));
		if (camCtrl.m_hotPlugCallback != m_scCtrl.m_hotPlugCallback ||
		    camCtrl.m_pHotPlugUserData != m_scCtrl.m_pHotPlugUserData)
		{
			return setHotPlugStatusCallback(camCtrl.m_hotPlugCallback, camCtrl.m_pHotPlugUserData);
		}
		return true;
	}

	bool w_Scepter::setToFExposureControlMode(bool bAuto)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_bAutoExposureToF = bAuto;

		ScStatus status = scSetExposureControlMode(m_scDevHandle, SC_TOF_SENSOR,
		    bAuto ? SC_EXPOSURE_CONTROL_MODE_AUTO : SC_EXPOSURE_CONTROL_MODE_MANUAL);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setToFExposureTime(int tExposure)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_tExposureToF = tExposure;

		ScStatus status = scSetExposureTime(m_scDevHandle,
		                                    SC_TOF_SENSOR,
		                                    tExposure);

		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setRGBExposureControlMode(bool bAuto)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_bAutoExposureRGB = bAuto;

		ScStatus status = scSetExposureControlMode(m_scDevHandle, SC_COLOR_SENSOR,
		    bAuto ? SC_EXPOSURE_CONTROL_MODE_AUTO : SC_EXPOSURE_CONTROL_MODE_MANUAL);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setRGBExposureTime(int tExposure)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_tExposureRGB = tExposure;

		ScStatus status = scSetExposureTime(m_scDevHandle,
		                                    SC_COLOR_SENSOR,
		                                    tExposure);

		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setTimeFilter(bool bON, int thr)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_timeFilter = {thr, bON};

		ScStatus status = scSetTimeFilterParams(m_scDevHandle, m_scCtrl.m_timeFilter);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setConfidenceFilter(bool bON, int thr)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_confidenceFilter = {thr, bON};

		ScStatus status = scSetConfidenceFilterParams(m_scDevHandle, m_scCtrl.m_confidenceFilter);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setFlyingPixelFilter(bool bON, int thr)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_flyingPixelFilter = {thr, bON};

		ScStatus status = scSetFlyingPixelFilterParams(m_scDevHandle, m_scCtrl.m_flyingPixelFilter);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setFillHole(bool bON)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_bFillHole = bON;

		ScStatus status = scSetFillHoleFilterEnabled(m_scDevHandle, bON);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setSpatialFilter(bool bON)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_bSpatialFilter = bON;

		ScStatus status = scSetSpatialFilterEnabled(m_scDevHandle, bON);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setHDR(bool bON)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_bHDR = bON;

		ScStatus status = scSetHDRModeEnabled(m_scDevHandle, bON);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setFrameRate(int fps)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		IF_F(fps <= 0);
		m_scCtrl.m_frameRate = fps;

		ScStatus status = scSetFrameRate(m_scDevHandle, fps);
		if (status == SC_OK)
		{
			m_tFrameInterval = 2 * 1000 / fps;
		}
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setWorkMode(ScWorkMode mode)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_workMode = mode;

		ScStatus status = scSetWorkMode(m_scDevHandle, mode);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setSoftwareTriggerParameter(uint8_t frameCount)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_softwareTriggerFrameCount = frameCount;

		ScStatus status = scSetSoftwareTriggerParameter(m_scDevHandle, frameCount);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setInputSignalParamsForHWTrigger(
	    uint32_t width, uint32_t interval, uint8_t polarity)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_hwTrigger = {width, interval, polarity};

		ScStatus status = scSetInputSignalParamsForHWTrigger(m_scDevHandle, m_scCtrl.m_hwTrigger);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setToFResolution(int width, int height)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		IF_F(width <= 0 || width > UINT16_MAX || height <= 0 || height > UINT16_MAX);
		m_scCtrl.m_resolutionToF = {static_cast<uint16_t>(width), static_cast<uint16_t>(height)};

		ScStatus status = scSetToFResolution(m_scDevHandle, width, height);
		if (status == SC_OK)
		{
			m_vSizeD = Vector2i(width, height);
		}
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setColorResolution(int width, int height)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		IF_F(width <= 0 || width > UINT16_MAX || height <= 0 || height > UINT16_MAX);
		m_scCtrl.m_resolutionRGB = {static_cast<uint16_t>(width), static_cast<uint16_t>(height)};

		ScStatus status = scSetColorResolution(m_scDevHandle, width, height);
		if (status == SC_OK)
		{
			m_vSizeRGB = Vector2i(width, height);
		}
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setColorPixelFormat(ScPixelFormat pixelFormat)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_pixelFormat = pixelFormat;

		ScStatus status = scSetColorPixelFormat(m_scDevHandle, pixelFormat);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setTransformColorImgToDepthSensorEnabled(bool bON)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_bTransformRGBToDepth = bON;

		ScStatus status = scSetTransformColorImgToDepthSensorEnabled(m_scDevHandle, bON);
		if (status == SC_OK)
		{
			m_btRGB = bON;
		}
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setTransformDepthImgToColorSensorEnabled(bool bON)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_bTransformDepthToRGB = bON;

		ScStatus status = scSetTransformDepthImgToColorSensorEnabled(m_scDevHandle, bON);
		if (status == SC_OK)
		{
			m_btDepth = bON;
		}
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setIRGMMGain(uint8_t gain)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_irGMMGain = gain;

		ScStatus status = scSetIRGMMGain(m_scDevHandle, gain);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setIRGMMCorrection(bool bON, int thr)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_irGMMCorrection = {thr, bON};

		ScStatus status = scSetIRGMMCorrection(m_scDevHandle, m_scCtrl.m_irGMMCorrection);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setColorGain(float gain)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_gainRGB = gain;

		ScStatus status = scSetColorGain(m_scDevHandle, gain);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setColorAECMaxExposureTime(int tExposure)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_tAECMaxExposureRGB = tExposure;

		ScStatus status = scSetColorAECMaxExposureTime(m_scDevHandle, tExposure);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setColorAECROI(uint16_t x, uint16_t y, uint16_t width, uint16_t height)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_aecROIRGBOrigin = {x, y};
		m_scCtrl.m_aecROIRGBSize = {width, height};

		ScStatus status = scSetColorAECROI(m_scDevHandle, x, y, width, height);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setExposureTimeOfHDR(uint8_t frameIndex, int tExposure)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_tExposureHDR[frameIndex] = tExposure;

		ScStatus status = scSetExposureTimeOfHDR(m_scDevHandle, frameIndex, tExposure);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setWDR(bool bON)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_bWDR = bON;

		ScStatus status = scSetWDRModeEnabled(m_scDevHandle, bON);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setExposureTimeOfWDR(uint8_t frameIndex, int tExposure)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_tExposureWDR[frameIndex] = tExposure;

		ScStatus status = scSetExposureTimeOfWDR(m_scDevHandle, frameIndex, tExposure);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setDeviceDHCPEnabled(bool bON)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_bDHCP = bON;

		ScStatus status = scSetDeviceDHCPEnabled(m_scDevHandle, bON);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setDeviceIPAddr(const string &ipAddr)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		IF_F(ipAddr.empty() || ipAddr.size() >= 16);
		m_scCtrl.m_deviceIPAddr = ipAddr;

		ScStatus status =
		    scSetDeviceIPAddr(m_scDevHandle, ipAddr.c_str(), static_cast<int32_t>(ipAddr.size()));
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setDeviceSubnetMask(const string &mask)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		IF_F(mask.empty() || mask.size() >= 16);
		m_scCtrl.m_deviceSubnetMask = mask;

		ScStatus status =
		    scSetDeviceSubnetMask(m_scDevHandle, mask.c_str(), static_cast<int32_t>(mask.size()));
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setRealTimeSyncConfig(const ScTimeSyncConfig &params)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_timeSync = params;

		ScStatus status = scSetRealTimeSyncConfig(m_scDevHandle, params);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setParamsByJson(const string &filePath)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_paramsJsonFile = filePath;

		ScStatus status = scSetParamsByJson(m_scDevHandle, m_scCtrl.m_paramsJsonFile.data());
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setHotPlugStatusCallback(PtrHotPlugStatusCallback pCallback,
	                                         const void *pUserData)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_hotPlugCallback = pCallback;
		m_scCtrl.m_pHotPlugUserData = pUserData;

		ScStatus status = scSetHotPlugStatusCallback(pCallback, pUserData);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setAIModuleEnabled(bool bON)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_bAIModule = bON;

		ScStatus status = scAIModuleSetEnabled(m_scDevHandle, bON);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setAIModuleWorkMode(ScAIModuleMode mode)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_aiWorkMode = mode;

		ScStatus status = scAIModuleSetWorkMode(m_scDevHandle, mode);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setAIModuleParam(uint32_t paramID, const std::vector<uint8_t> &data)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		IF_F(data.size() > UINT16_MAX);
		m_scCtrl.m_aiParams[paramID] = data;

		std::vector<uint8_t> &param = m_scCtrl.m_aiParams[paramID];
		ScStatus status = scAIModuleSetParam(m_scDevHandle, paramID, param.data(),
		                                     static_cast<uint16_t>(param.size()));
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setAIModuleInputFrameTypeEnabled(ScFrameType frameType, bool bON)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_aiInputFrames[frameType] = bON;

		ScStatus status = scAIModuleSetInputFrameTypeEnabled(m_scDevHandle, frameType, bON);
		return (status == SC_OK) ? true : false;
	}

	bool w_Scepter::setAIModulePreviewFrameTypeEnabled(ScFrameType frameType, bool bON)
	{
		std::lock_guard<std::recursive_mutex> lock(m_mutexScFrame);
		m_scCtrl.m_aiPreviewFrames[frameType] = bON;

		ScStatus status = scAIModuleSetPreviewFrameTypeEnabled(m_scDevHandle, frameType, bON);
		return (status == SC_OK) ? true : false;
	}

	json w_Scepter::configValues(void)
	{
		json config = {{"bRGB", m_bRGB}, {"bDepth", m_bDepth}, {"bIR", m_bIR},
		               {"bPCL", m_bPCL}, {"bPCLRGB", m_bPCLRGB}, {"pclStride", m_pclStride},
		               {"pclColorMaxAgeMs", m_pclColorMaxAgeMs}, {"dScale", m_dScale}};
		visitScControls(m_scCtrl,
		                [&config](const char *key, auto &value, const char *)
		                {
			                config[key] = value;
		                });
		return config;
	}

	json w_Scepter::controlSchema(void)
	{
		json schema = json::array();
		for (const char *key : {"bRGB", "bDepth", "bIR", "bPCL", "bPCLRGB"})
		{
			schema.push_back(scFieldSpec(key, false, "Streams and point cloud"));
		}
		json stride = scFieldSpec("pclStride", static_cast<uint16_t>(1), "Streams and point cloud");
		stride["min"] = 1;
		schema.push_back(stride);
		json colorAge = scFieldSpec("pclColorMaxAgeMs", 1000, "Streams and point cloud");
		colorAge["max"] = 10000;
		colorAge["hint"] =
		    "Reuse aligned color for at most this many milliseconds; 0 requires the same capture. Depth keeps updating when color expires.";
		schema.push_back(colorAge);
		schema.push_back(scFieldSpec("dScale", 1.0f, "Streams and point cloud"));
		visitScControls(m_scCtrl,
		                [&schema](const char *key, auto &value, const char *category)
		                {
			                schema.push_back(scFieldSpec(key, value, category));
		                });
		return schema;
	}

	bool w_Scepter::applyConfig(const json &patch, bool device, json &errors)
	{
		errors = json::object();
		if (!patch.is_object())
		{
			errors["config"] = "Expected a JSON object";
			return false;
		}
		json specs = json::object();
		for (const auto &spec : controlSchema())
		{
			specs[spec["key"].get<string>()] = spec;
		}
		for (auto it = patch.begin(); it != patch.end(); ++it)
		{
			try
			{
				if (!specs.contains(it.key()))
				{
					throw std::invalid_argument("Unknown parameter");
				}
				validateScValue(it.value(), specs[it.key()]);
			}
			catch (const std::exception &cause)
			{
				errors[it.key()] = cause.what();
			}
		}
		IF_F(!errors.empty());
		if (device && !m_bOpened)
		{
			errors["device"] = "Camera is not open";
			return false;
		}

		ScCtrl candidate = m_scCtrl;
		visitScControls(candidate,
		                [&patch](const char *key, auto &value, const char *)
		                {
			                if (patch.contains(key))
			                {
				                value = patch[key].get<std::decay_t<decltype(value)>>();
			                }
		                });
		// HDR and auto ToF exposure are mutually exclusive. Selecting either mode
		// updates the paired control in the reply and in the complete saved snapshot.
		json changed = patch;
		if (patch.value("scHDR", false))
		{
			candidate.m_bAutoExposureToF = false;
			changed["scAutoExposureToF"] = false;
		}
		else if (patch.value("scAutoExposureToF", false))
		{
			candidate.m_bHDR = false;
			changed["scHDR"] = false;
		}
		// Keep a full-frame AEC ROI full-frame when changing color resolution.
		if (m_scCtrl.m_aecROIRGBOrigin.x == 0 && m_scCtrl.m_aecROIRGBOrigin.y == 0 &&
		    m_scCtrl.m_aecROIRGBSize.width == m_scCtrl.m_resolutionRGB.width &&
		    m_scCtrl.m_aecROIRGBSize.height == m_scCtrl.m_resolutionRGB.height)
		{
			if (patch.contains("scColorWidth") && !patch.contains("scColorAECROIWidth"))
			{
				candidate.m_aecROIRGBSize.width = candidate.m_resolutionRGB.width;
				changed["scColorAECROIWidth"] = candidate.m_aecROIRGBSize.width;
			}
			if (patch.contains("scColorHeight") && !patch.contains("scColorAECROIHeight"))
			{
				candidate.m_aecROIRGBSize.height = candidate.m_resolutionRGB.height;
				changed["scColorAECROIHeight"] = candidate.m_aecROIRGBSize.height;
			}
		}
		if (static_cast<uint32_t>(candidate.m_aecROIRGBOrigin.x) + candidate.m_aecROIRGBSize.width >
		        candidate.m_resolutionRGB.width ||
		    static_cast<uint32_t>(candidate.m_aecROIRGBOrigin.y) +
		            candidate.m_aecROIRGBSize.height >
		        candidate.m_resolutionRGB.height)
		{
			errors["scColorAECROIWidth"] = "Color AEC ROI must fit inside the color resolution";
			return false;
		}
		bool restart = false;
		for (auto it = changed.begin(); it != changed.end(); ++it)
		{
			if (specs[it.key()].value("restart", false))
			{
				restart = true;
			}
		}
		if (device && restart && scStopStream(m_scDevHandle) != SC_OK)
		{
			errors["device"] = "Could not stop capture to change stream settings";
			return false;
		}
		if (device)
		{
			clearScFrames();
			applyScControls(candidate, changed, false, errors);
			if (restart)
			{
				if (scGetSensorIntrinsicParameters(m_scDevHandle, SC_TOF_SENSOR, &m_scCamParams) !=
				    SC_OK)
				{
					errors["calibration"] = "Could not refresh camera calibration";
				}
				if (scStartStream(m_scDevHandle) != SC_OK)
				{
					errors["device"] = "Could not restart camera capture";
					close();
				}
			}
		}
		else
		{
			m_scCtrl = candidate;
			m_btRGB = candidate.m_bTransformRGBToDepth;
			m_btDepth = candidate.m_bTransformDepthToRGB;
			m_vSizeD = Vector2i(candidate.m_resolutionToF.width, candidate.m_resolutionToF.height);
			m_vSizeRGB =
			    Vector2i(candidate.m_resolutionRGB.width, candidate.m_resolutionRGB.height);
		}
		jKv(patch, "bRGB", m_bRGB);
		jKv(patch, "bDepth", m_bDepth);
		jKv(patch, "bIR", m_bIR);
		jKv(patch, "bPCL", m_bPCL);
		jKv(patch, "bPCLRGB", m_bPCLRGB);
		jKv(patch, "pclStride", m_pclStride);
		jKv(patch, "dScale", m_dScale);
		jKv(patch, "pclColorMaxAgeMs", m_pclColorMaxAgeMs);
		return errors.empty();
	}

	void w_Scepter::applyScControls(const ScCtrl &requested, const json &changed, bool all,
	                                json &errors)
	{
		// Setters cache their requested value before calling the SDK. On failure,
		// restore that control's previous value so the browser sees accepted state.
		const json before = configValues();
		const ScCtrl control = requested; // callers may pass m_scCtrl itself
		m_scCtrl = control;
		if (!control.m_paramsJsonFile.empty() && changed.contains("scParamsJsonFile"))
		{
			all = true;
		}
		json selectedKeys = changed;
		selectDependentControls(changed, selectedKeys, "scWorkMode",
		                        {"scSoftwareTriggerFrameCount", "scHWTriggerWidth"});
		selectDependentControls(changed, selectedKeys, "scAutoExposureToF",
		                        {"scExposureTimeToF"});
		selectDependentControls(changed, selectedKeys, "scHDR",
		                        {"scHDRExposureTimes"});
		selectDependentControls(changed, selectedKeys, "scWDR",
		                        {"scWDRExposureTimes"});
		selectDependentControls(changed, selectedKeys, "scAutoExposureRGB",
		                        {"scExposureTimeRGB", "scColorGain", "scColorAECMaxExposureTime",
		                         "scColorAECROIX"});
		selectDependentControls(changed, selectedKeys, "scAIModuleEnabled",
		                        {"scAIModuleWorkMode", "scAIModuleParams", "scAIModuleInputFrames",
		                         "scAIModulePreviewFrames"});
		selectDependentControls(changed, selectedKeys, "scDHCPEnabled",
		                        {"scDeviceIPAddr", "scDeviceSubnetMask"});
		const ControlApplier apply{all, selectedKeys, errors, m_scCtrl, before};
		apply({"scParamsJsonFile"}, !control.m_paramsJsonFile.empty(),
		      [this, &control]
		      {
			      return setParamsByJson(control.m_paramsJsonFile);
		      });
		apply({"scFrameRate"}, true,
		      [this, &control]
		      {
			      return setFrameRate(control.m_frameRate);
		      });
		apply({"scWorkMode"}, true,
		      [this, &control]
		      {
			      return setWorkMode(control.m_workMode);
		      });
		apply({"scSoftwareTriggerFrameCount"}, m_scCtrl.m_workMode == SC_SOFTWARE_TRIGGER_MODE,
		      [this, &control]
		      {
			      return setSoftwareTriggerParameter(control.m_softwareTriggerFrameCount);
		      });
		apply({"scHWTriggerWidth", "scHWTriggerInterval", "scHWTriggerPolarity"},
		      m_scCtrl.m_workMode == SC_HARDWARE_TRIGGER_MODE,
		      [this, &control]
		      {
			      return setInputSignalParamsForHWTrigger(
			          control.m_hwTrigger.width,
			          control.m_hwTrigger.interval,
			          control.m_hwTrigger.polarity);
		      });
		apply({"scToFWidth", "scToFHeight"}, true,
		      [this, &control]
		      {
			      return setToFResolution(control.m_resolutionToF.width,
			                              control.m_resolutionToF.height);
		      });
		apply({"scColorWidth", "scColorHeight"}, true,
		      [this, &control]
		      {
			      return setColorResolution(control.m_resolutionRGB.width,
			                                control.m_resolutionRGB.height);
		      });
		apply({"scPixelFormat"}, true,
		      [this, &control]
		      {
			      return setColorPixelFormat(static_cast<ScPixelFormat>(control.m_pixelFormat));
		      });
		apply({"scTransformColorToDepth"}, true,
		      [this, &control]
		      {
			      return setTransformColorImgToDepthSensorEnabled(control.m_bTransformRGBToDepth);
		      });
		apply({"scTransformDepthToColor"}, true,
		      [this, &control]
		      {
			      return setTransformDepthImgToColorSensorEnabled(control.m_bTransformDepthToRGB);
		      });
		apply({"scHDR"}, !control.m_bHDR,
		      [this]
		      {
			      return setHDR(false);
		      });
		apply({"scAutoExposureToF"}, true,
		      [this, &control]
		      {
			      return setToFExposureControlMode(control.m_bAutoExposureToF);
		      });
		apply({"scExposureTimeToF"}, !m_scCtrl.m_bAutoExposureToF,
		      [this, &control]
		      {
			      return setToFExposureTime(control.m_tExposureToF);
		      });
		apply({"scHDR"}, control.m_bHDR,
		      [this]
		      {
			      return setHDR(true);
		      });
		apply.entries("scHDRExposureTimes", m_scCtrl.m_bHDR, m_scCtrl.m_tExposureHDR,
		              control.m_tExposureHDR,
		              [this](auto index, const auto &value)
		              {
			              return setExposureTimeOfHDR(index, value);
		              });
		apply({"scWDR"}, true,
		      [this, &control]
		      {
			      return setWDR(control.m_bWDR);
		      });
		apply.entries("scWDRExposureTimes", m_scCtrl.m_bWDR, m_scCtrl.m_tExposureWDR,
		              control.m_tExposureWDR,
		              [this](auto index, const auto &value)
		              {
			              return setExposureTimeOfWDR(index, value);
		              });
		apply({"scAutoExposureRGB"}, true,
		      [this, &control]
		      {
			      return setRGBExposureControlMode(control.m_bAutoExposureRGB);
		      });
		apply({"scExposureTimeRGB"}, !m_scCtrl.m_bAutoExposureRGB,
		      [this, &control]
		      {
			      return setRGBExposureTime(control.m_tExposureRGB);
		      });
		apply({"scColorGain"}, !m_scCtrl.m_bAutoExposureRGB,
		      [this, &control]
		      {
			      return setColorGain(control.m_gainRGB);
		      });
		apply({"scColorAECMaxExposureTime"}, m_scCtrl.m_bAutoExposureRGB,
		      [this, &control]
		      {
			      return setColorAECMaxExposureTime(control.m_tAECMaxExposureRGB);
		      });
		apply({"scColorAECROIX", "scColorAECROIY", "scColorAECROIWidth", "scColorAECROIHeight"},
		      m_scCtrl.m_bAutoExposureRGB,
		      [this, &control]
		      {
			      return setColorAECROI(control.m_aecROIRGBOrigin.x, control.m_aecROIRGBOrigin.y,
			                            control.m_aecROIRGBSize.width,
			                            control.m_aecROIRGBSize.height);
		      });
		apply({"scIRGMMGain"}, true,
		      [this, &control]
		      {
			      return setIRGMMGain(control.m_irGMMGain);
		      });
		apply({"scIRGMMCorrectionEnabled", "scIRGMMCorrectionThreshold"}, true,
		      [this, &control]
		      {
			      return setIRGMMCorrection(control.m_irGMMCorrection.enable,
			                                control.m_irGMMCorrection.threshold);
		      });
		apply({"scTimeFilterEnabled", "scTimeFilterThreshold"}, true,
		      [this, &control]
		      {
			      return setTimeFilter(control.m_timeFilter.enable, control.m_timeFilter.threshold);
		      });
		apply({"scConfidenceFilterEnabled", "scConfidenceFilterThreshold"}, true,
		      [this, &control]
		      {
			      return setConfidenceFilter(control.m_confidenceFilter.enable,
			                                 control.m_confidenceFilter.threshold);
		      });
		apply({"scFlyingPixelFilterEnabled", "scFlyingPixelFilterThreshold"}, true,
		      [this, &control]
		      {
			      return setFlyingPixelFilter(control.m_flyingPixelFilter.enable,
			                                  control.m_flyingPixelFilter.threshold);
		      });
		apply({"scFillHoleEnabled"}, true,
		      [this, &control]
		      {
			      return setFillHole(control.m_bFillHole);
		      });
		apply({"scSpatialFilterEnabled"}, true,
		      [this, &control]
		      {
			      return setSpatialFilter(control.m_bSpatialFilter);
		      });
		apply({"scTimeSyncMode", "scNTPServerIP"}, true,
		      [this, &control]
		      {
			      return setRealTimeSyncConfig(control.m_timeSync);
		      });
		apply({"scAIModuleWorkMode"}, control.m_bAIModule,
		      [this, &control]
		      {
			      return setAIModuleWorkMode(control.m_aiWorkMode);
		      });
		apply.entries("scAIModuleParams", control.m_bAIModule, m_scCtrl.m_aiParams,
		              control.m_aiParams,
		              [this](auto index, const auto &value)
		              {
			              return setAIModuleParam(index, value);
		              });
		apply.entries("scAIModuleInputFrames", control.m_bAIModule, m_scCtrl.m_aiInputFrames,
		              control.m_aiInputFrames,
		              [this](auto index, const auto &value)
		              {
			              return setAIModuleInputFrameTypeEnabled(index, value);
		              });
		apply.entries("scAIModulePreviewFrames", control.m_bAIModule, m_scCtrl.m_aiPreviewFrames,
		              control.m_aiPreviewFrames,
		              [this](auto index, const auto &value)
		              {
			              return setAIModulePreviewFrameTypeEnabled(index, value);
		              });
		apply({"scAIModuleEnabled"}, true,
		      [this, &control]
		      {
			      return setAIModuleEnabled(control.m_bAIModule);
		      });
		// Network changes go last because they can disconnect the camera.
		apply({"scDHCPEnabled"}, true,
		      [this, &control]
		      {
			      return setDeviceDHCPEnabled(control.m_bDHCP);
		      });
		apply({"scDeviceSubnetMask"}, !control.m_bDHCP && !control.m_deviceSubnetMask.empty(),
		      [this, &control]
		      {
			      return setDeviceSubnetMask(control.m_deviceSubnetMask);
		      });
		apply({"scDeviceIPAddr"}, !control.m_bDHCP && !control.m_deviceIPAddr.empty(),
		      [this, &control]
		      {
			      return setDeviceIPAddr(control.m_deviceIPAddr);
		      });
	}

	bool w_Scepter::updateScRGBD(void)
	{
		auto frameLock = lockScForWork();
		IF_F(!m_bOpened || !m_scDevHandle);
		// Readiness is independent for each channel. A timeout or color-only
		// capture must not discard depth that the PCL worker has not consumed.
		ScFrame scfRGB = {};
		ScFrame scfDepth = {};
		ScFrame scfTransformedRGB = {};
		ScFrame scfTransformedDepth = {};
		ScFrame scfIR = {};
		ScFrameReady sFr = {0};
		ScStatus status = scGetFrameReady(m_scDevHandle,
		                                  m_tFrameInterval,
		                                  &sFr);
		// if(status == cam_lost)
		// 	m_bOpened = false;

		IF_F(status != SC_OK);

		Mat mRGB;
		Mat mDepth;
		Mat mtRGB;
		Mat mtDepth;
		ScPCLFrame pclFrame;
		const uint64_t tStamp = getTns();

		if (m_bRGB && sFr.color == 1)
		{
			status = scGetFrame(m_scDevHandle, SC_COLOR_FRAME, &scfRGB);
			if (status == SC_OK && copyScFrame(scfRGB, mRGB))
			{
				m_vSizeRGB = Vector2i(mRGB.cols, mRGB.rows);
				if (m_pRGBout)
				{
					m_pRGBout->set(mRGB, tStamp);
				}
			}
		}

		if (m_bDepth && sFr.depth == 1)
		{
			status = scGetFrame(m_scDevHandle, SC_DEPTH_FRAME, &scfDepth);
			if (status == SC_OK && scfDepth.pixelFormat == SC_PIXEL_FORMAT_DEPTH_MM16 &&
			    copyScFrame(scfDepth, mDepth))
			{
				m_vSizeD = Vector2i(mDepth.cols, mDepth.rows);
				if (m_pPCLout && (m_bPCL || m_bPCLRGB))
				{
					// Finish SDK work before releasing the capture lock. Requiring
					// the PCL worker to acquire it can starve that worker while the
					// capture thread repeatedly blocks waiting for the next frame.
					ScFrame depth = scfDepth;
					depth.pFrameData = mDepth.data;
					depth.dataLen = mDepth.total() * mDepth.elemSize();
					pclFrame.m_points.resize(mDepth.total());
					if (scConvertDepthFrameToPointCloudVector(
					        m_scDevHandle, &depth, pclFrame.m_points.data()) == SC_OK)
					{
						pclFrame.m_width = mDepth.cols;
						pclFrame.m_height = mDepth.rows;
						pclFrame.m_stride = m_pclStride;
						pclFrame.m_scale = m_dScale;
						pclFrame.m_bColor = m_bPCLRGB && m_btRGB;
						pclFrame.m_colorMaxAgeMs = m_pclColorMaxAgeMs;
						pclFrame.m_tStamp = tStamp;
						pclFrame.m_tDevice = scfDepth.deviceTimestamp;
					}
				}
				mDepth.convertTo(mDepth, CV_32FC1, m_dScale, m_dOfs);
				if (m_pDout)
				{
					m_pDout->set(mDepth, tStamp);
				}
			}
		}

		if (m_btRGB && sFr.transformedColor == 1)
		{
			status = scGetFrame(m_scDevHandle, SC_TRANSFORM_COLOR_IMG_TO_DEPTH_SENSOR_FRAME,
			                    &scfTransformedRGB);
			if (status != SC_OK || !copyScFrame(scfTransformedRGB, mtRGB) ||
			    mtRGB.type() != CV_8UC3)
			{
				mtRGB.release();
			}
		}

		if (m_btDepth && sFr.transformedDepth == 1)
		{
			status = scGetFrame(m_scDevHandle, SC_TRANSFORM_DEPTH_IMG_TO_COLOR_SENSOR_FRAME,
			                    &scfTransformedDepth);
			if (status == SC_OK && scfTransformedDepth.pixelFormat == SC_PIXEL_FORMAT_DEPTH_MM16 &&
			    copyScFrame(scfTransformedDepth, mtDepth))
			{
				mtDepth.convertTo(mtDepth, CV_32FC1, m_dScale, m_dOfs);
			}
		}

		if (m_bIR && sFr.ir == 1 && m_pIRout)
		{
			Mat mIR;
			status = scGetFrame(m_scDevHandle, SC_IR_FRAME, &scfIR);
			if (status == SC_OK && copyScFrame(scfIR, mIR))
			{
				m_pIRout->set(mIR, tStamp);
			}
		}

		// Publish pairs from this capture together; never combine stale channels.
		if (m_pRGBDout && !mRGB.empty() && !mDepth.empty())
		{
			m_pRGBDout->set(mRGB, mDepth, tStamp);
		}

		if (m_pRGBDToDepthout && !mtRGB.empty() && !mDepth.empty())
		{
			m_pRGBDToDepthout->set(mtRGB, mDepth, tStamp);
		}

		if (m_pRGBDToRGBout && !mRGB.empty() && !mtDepth.empty())
		{
			m_pRGBDToRGBout->set(mRGB, mtDepth, tStamp);
		}

		{
			std::lock_guard<std::mutex> lock(m_mutexPCL);
			if (!mtRGB.empty())
			{
				m_colorPCL = mtRGB;
				m_tColorPCL = tStamp;
				m_tColorDevice = scfTransformedRGB.deviceTimestamp;
			}
			if (pclFrame.m_tStamp)
			{
				// One pending slot keeps the latest frame when postprocessing is
				// slower than capture, without building a backlog of stale depth.
				m_pclFrame = std::move(pclFrame);
				m_bPCLFrame = true;
			}
		}

		return true;
	}

	std::unique_lock<std::recursive_mutex> w_Scepter::lockScForWork(void)
	{
		// Outer capture/jsonCmd entrypoints take admission before waiting for the
		// SDK lock. A waiting command keeps the next capture from reacquiring the
		// unfair recursive mutex indefinitely when capture exceeds its FPS budget.
		// Nested open/close/setter calls must use the recursive mutex directly.
		std::lock_guard<std::mutex> admission(m_scAdmission);
		return std::unique_lock<std::recursive_mutex>(m_mutexScFrame);
	}

	void w_Scepter::update(void)
	{
		ScStatus status = scInitialize();

		if (status != ScStatus::SC_OK)
		{
			LOG_E("ScInitialize failed");
			return;
		}
		m_bScInitialized = true;

		while (m_pT->bRun())
		{
			bool opened;
			{
				auto lock = lockScForWork();
				opened = open();
			}
			if (!opened)
			{
				LOG_E("Cannot open Scense");
				m_pT->sleepT(kNsPerSec);
				continue;
			}

			m_pT->autoFPS();

			if (updateScRGBD())
			{
				m_pTpp->run();
			}
		}
	}

	void w_Scepter::updatePCL(void)
	{
		NULL_(m_pPCLout);

		ScPCLFrame frame;
		Mat color;
		{
			std::lock_guard<std::mutex> lock(m_mutexPCL);
			IF_(!m_bPCLFrame);
			frame = std::move(m_pclFrame);
			m_bPCLFrame = false;

			const uint64_t now = getTns();
			const uint64_t maxAge = static_cast<uint64_t>(frame.m_colorMaxAgeMs) * kNsPerMs;
			const uint64_t depthTime = frame.m_tDevice;
			const uint64_t skew = depthTime > m_tColorDevice ? depthTime - m_tColorDevice
			                                                 : m_tColorDevice - depthTime;
			const bool sameCapture = frame.m_tStamp == m_tColorPCL;
			const bool recent = m_tColorPCL && now >= m_tColorPCL && now - m_tColorPCL <= maxAge &&
			    (!depthTime || !m_tColorDevice ||
			                     skew <= static_cast<uint64_t>(frame.m_colorMaxAgeMs));
			if (frame.m_bColor && !m_colorPCL.empty() &&
			    m_colorPCL.cols == frame.m_width && m_colorPCL.rows == frame.m_height &&
			    (frame.m_colorMaxAgeMs == 0 ? sameCapture : recent))
			{
				// Each capture assigns a new owned Mat; the worker can retain this
				// snapshot after releasing the PCL lock without another image copy.
				color = m_colorPCL;
			}
		}

		constexpr float kColorScale = 1.0f / 255.0f;
		const int width = frame.m_width;
		const int height = frame.m_height;
		const int stride = frame.m_stride;
		const float scale = frame.m_scale;
		const uint64_t tStamp = frame.m_tStamp;

		vector<GEOMETRY_POINT> vPCL;
		vPCL.reserve(frame.m_points.size());

		// Sample in image space so XYZ and aligned color use the same original
		// pixel. Keep SDK conversion at native resolution to preserve calibration.
		for (int y = 0; y < height; y += stride)
		{
			for (int x = 0; x < width; x += stride)
			{
				const size_t pixelIdx = static_cast<size_t>(y) * width + x;
				const auto &vertex = frame.m_points[pixelIdx];

				// Keep validation and scaling scalar, as in Orbbec. Eigen expression
				// evaluation per pixel is costly in unoptimized camera/debug builds.
				IF_CONT(!std::isfinite(vertex.x) || !std::isfinite(vertex.y) ||
				        !std::isfinite(vertex.z) ||
				        vertex.z <= 0 || vertex.z == UINT16_MAX);
				const Vector3f vP(vertex.x * scale, vertex.y * scale, vertex.z * scale);
				Vector3f vC(1.f, 1.f, 1.f);
				if (!color.empty())
				{
					const uint8_t *pC = color.ptr<uint8_t>() + pixelIdx * 3;
					vC = Vector3f(pC[2] * kColorScale, pC[1] * kColorScale, pC[0] * kColorScale);
				}
				vPCL.push_back({vP, vC, tStamp});
			}
		}

		transformPCL(vPCL);
		m_pPCLout->set(vPCL, tStamp);
	}

	void w_Scepter::clearScFrames(void)
	{
		std::lock_guard<std::mutex> lock(m_mutexPCL);
		m_bPCLFrame = false;
		m_pclFrame = {};
		m_colorPCL.release();
		m_tColorPCL = m_tColorDevice = 0;
	}

	void w_Scepter::updateTPP(void)
	{
		while (m_pTpp->bRun())
		{
			// Bound the wait so a wakeup during processing cannot strand a frame.
			m_pTpp->autoFPS();

			updatePCL();
		}
	}
}
