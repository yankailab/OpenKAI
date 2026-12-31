#include "w_RealSense.h"
#include "../../Instance/JsonOrder.h"
#include "RealSenseOptions.h"
#include "../../Protocol/w_JSONBase.h"

#include <chrono>

namespace kai
{
    namespace
    {
        void restoreOption(json &hardwareBefore, std::pair<const string, rs2::options> &target,
                           json &errors, const string &key)
        {
            try
            {
                const auto id = realsense::optionId(key);
                const auto &value = hardwareBefore[target.first][key];
                if (realsense::optionValue(target.second, id) != value)
                {
                    realsense::setOption(target.second, id, value);
                }
            }
            catch (const std::exception &cause)
            {
                errors["rollback." + target.first + "." + key] = cause.what();
            }
        }

        uint64_t steadyNs()
        {
            return std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count();
        }

        bool fresh(uint64_t now, uint64_t last)
        {
            return last && (last >= now || now - last <= kNsPerSec / 2);
        }

        bool expired(uint64_t now, uint64_t timeout, uint64_t last)
        {
            return now > last && now - last > timeout;
        }

        uint64_t frameNs(const rs2::frame &frame)
        {
            const double ns = frame.get_timestamp() * kNsPerMs;
            if (!std::isfinite(ns) || ns <= 0 || ns >= static_cast<double>(UINT64_MAX))
            {
                return 0;
            }
            return static_cast<uint64_t>(ns);
        }

        int optionPriority(const string &key, const json &value)
        {
            if (key == "RS2_OPTION_VISUAL_PRESET")
            {
                return 0;
            }
            if (key == "RS2_OPTION_ENABLE_AUTO_EXPOSURE" ||
                key == "RS2_OPTION_ENABLE_AUTO_WHITE_BALANCE")
            {
                const bool enabled = value.is_boolean()
                                         ? value.get<bool>()
                                         : value.is_number() && value.get<double>() != 0;
                return enabled ? 3 : 1;
            }
            if (key == "RS2_OPTION_HDR_ENABLED" || key == "RS2_OPTION_SEQUENCE_ID" ||
                key == "RS2_OPTION_AUTO_EXPOSURE_LIMIT_TOGGLE" ||
                key == "RS2_OPTION_AUTO_GAIN_LIMIT_TOGGLE")
            {
                return 1;
            }
            return 2;
        }

    }

    template <class Entry>
    static const char *streamFieldType(const json &settingValue, const Entry &entry)
    {
        if (settingValue.is_boolean())
        {
            return "bool";
        }
        if (settingValue.is_string())
        {
            return "string";
        }
        if (settingValue.is_array())
        {
            return entry.key() == "vRangeD" ? "range" : "size";
        }
        return settingValue.is_number_integer() ? "int" : "float";
    }

    w_RealSense::w_RealSense()
    {
        m_vSizeRGB = Vector2i(640, 480);
        m_vSizeD = Vector2i(640, 480);
    }

    w_RealSense::~w_RealSense()
    {
        stop();
    }

    bool w_RealSense::loadConfig()
    {
        std::lock_guard<std::recursive_mutex> lock(m_deviceMutex);
        IF_F(!w_ModuleBase::loadConfig());
        // Camera settings use the same validated schema as JSON command updates.
        json patch = json::object();
        json errors;
        const json values = configValues();
        for (const auto &entry : values.items())
        {
            if (m_pJ->contains(entry.key()))
            {
                patch[entry.key()] = (*m_pJ)[entry.key()];
            }
        }
        if (!applyConfig(patch, false, errors))
        {
            LOG_E(JsonOrder::dumpErrors(errors, "w_RealSense"));
            return false;
        }
        DEL(m_pTpp);
        m_pTpp = createThread(jK(*m_pJ, "threadPP"), "threadPP");
        return m_pTpp != nullptr;
    }

    bool w_RealSense::saveConfig(bool bExport)
    {
        std::lock_guard<std::recursive_mutex> lock(m_deviceMutex);
        IF_F(!w_ModuleBase::saveConfig(false));
        IF_F(m_pTpp && !m_pTpp->saveConfig(false));
        m_pJ->update(configValues());
        return !bExport || m_pJcfg->saveToFile();
    }

    bool w_RealSense::start()
    {
        if (!m_pT || !m_pTpp)
        {
            return false;
        }
        if (!m_pTpp->startThread(getTPP, this))
        {
            return false;
        }
        if (!m_pT->startThread(getUpdate, this))
        {
            m_pTpp->join();
            return false;
        }
        return true;
    }

    void w_RealSense::stop()
    {
        if (m_pT)
        {
            m_pT->stop();
        }
        if (m_pTpp)
        {
            m_pTpp->stop();
        }
        if (m_pT)
        {
            m_pT->join();
        }
        if (m_pTpp)
        {
            m_pTpp->join();
        }
        close();
    }

    bool w_RealSense::open()
    {
        std::lock_guard<std::recursive_mutex> lock(m_deviceMutex);
        if (m_bOpened)
        {
            return true;
        }
        try
        {
            rs2::config config;
            config.disable_all_streams();
            if (!m_sn.empty())
            {
                config.enable_device(m_sn);
            }
            if (m_bDepth)
            {
                config.enable_stream(RS2_STREAM_DEPTH, m_vSizeD.x(), m_vSizeD.y(), RS2_FORMAT_Z16,
                                     m_devFPSD);
            }
            if (m_bRGB)
            {
                config.enable_stream(RS2_STREAM_COLOR, m_vSizeRGB.x(), m_vSizeRGB.y(),
                                     RS2_FORMAT_BGR8, m_devFPS);
            }
            if (m_bIR)
            {
                config.enable_stream(RS2_STREAM_INFRARED, 1, m_vSizeD.x(), m_vSizeD.y(),
                                     RS2_FORMAT_Y8, m_devFPSD);
            }
            if (m_bIMU)
            {
                config.enable_stream(RS2_STREAM_ACCEL, RS2_FORMAT_MOTION_XYZ32F, m_accelFPS);
                config.enable_stream(RS2_STREAM_GYRO, RS2_FORMAT_MOTION_XYZ32F, m_gyroFPS);
            }
            m_profile = config.resolve(m_pipeline);
            m_sensors.clear();
            for (auto sensor : m_profile.get_device().query_sensors())
            {
                string domain;
                for (const auto &profile : sensor.get_stream_profiles())
                {
                    if (profile.stream_type() == RS2_STREAM_DEPTH)
                    {
                        domain = "depth";
                        break;
                    }
                    if (profile.stream_type() == RS2_STREAM_COLOR)
                    {
                        domain = "color";
                    }
                    if (profile.stream_type() == RS2_STREAM_ACCEL ||
                        profile.stream_type() == RS2_STREAM_GYRO)
                    {
                        domain = "motion";
                    }
                }
                if (!domain.empty())
                {
                    m_sensors.emplace(domain, sensor);
                }
            }
            // Stateful processing blocks must not carry frames across a restart.
            m_temporal = rs2::temporal_filter();
            m_align = rs2::align(RS2_STREAM_COLOR);
            m_pointcloud = rs2::pointcloud();
            m_preStreamWritable.clear();
            discoverOptions();
            applyOptions();
            m_lastVideo = m_lastAccel = m_lastGyro = steadyNs();
            m_profile = m_pipeline.start(config,
                                         [this](rs2::frame frame)
                                         {
                                             receiveFrame(std::move(frame));
                                         });
            m_pipelineStarted = true;
            if (m_bDepth)
            {
                m_dScale = m_profile.get_device().first<rs2::depth_sensor>().get_depth_scale();
            }
            m_bOpened = true;
            m_lastError.clear();
            LOG_I(string("RealSense opened: ") +
                  m_profile.get_device().get_info(RS2_CAMERA_INFO_NAME));
            return true;
        }
        catch (const std::exception &cause)
        {
            m_lastError = cause.what();
            LOG_E("RealSense open: " + m_lastError);
            close();
            return false;
        }
    }

    void w_RealSense::close()
    {
        std::lock_guard<std::recursive_mutex> lock(m_deviceMutex);
        if (m_pipelineStarted)
        {
            try
            {
                m_pipeline.stop();
            }
            catch (const std::exception &cause)
            {
                LOG_E(cause.what());
            }
            m_pipelineStarted = false;
        }
        rs2::frame old;
        while (m_frames.poll_for_frame(&old))
        {
        }
        m_sensors.clear();
        {
            std::lock_guard<std::mutex> previewLock(m_imuPreviewMutex);
            if (m_bIMUPreview)
            {
                m_imuPreview.reset();
            }
        }
        w_RGBDBase::close();
    }

    void w_RealSense::console(void *pConsole)
    {
        auto lock = lockDeviceForWork();
        w_RGBDBase::console(pConsole);
        if (pConsole)
        {
            static_cast<w_Console *>(pConsole)->addMsg(
                "RealSense frames=" + std::to_string(m_nVideo.load()) +
            " accel=" +
                std::to_string(m_nAccel.load()) + " gyro=" + std::to_string(m_nGyro.load()));
        }
    }

    void w_RealSense::jsonCmd(const json &request, void *pJSONBase)
    {
        auto lock = lockDeviceForWork();
        auto *endpoint = static_cast<w_JSONBase *>(pJSONBase);
        if (!endpoint || !request.is_object() || !request.contains("cmd") ||
            !request["cmd"].is_string())
        {
            return;
        }
        const string cmd = request["cmd"].get<string>();
        if (cmd != "getConfig" && cmd != "setConfig" && cmd != "saveConfig" && cmd != "getIMU")
        {
            return;
        }
        json reply = {{"cmd", cmd}, {"module", getName()}, {"bSuccess", true}};
        if (request.contains("requestId"))
        {
            reply["requestId"] = request["requestId"];
        }
        try
        {
            if (cmd == "getIMU")
            {
                reply.update(imuValues());
            }
            else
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
                }
                reply["config"] = configValues();
                reply["schema"] = controlSchema();
                reply["deviceOpen"] = m_bOpened;
                reply["status"] = {{"videoFrames", m_nVideo.load()},
                                   {"accelSamples", m_nAccel.load()},
                                   {"gyroSamples", m_nGyro.load()},
                                   {"lastError", m_lastError}};
                if (!m_lastError.empty())
                {
                    reply["error"] = m_lastError;
                }
            }
        }
        catch (const std::exception &cause)
        {
            reply["bSuccess"] = false;
            reply["error"] = cause.what();
        }
        const JsonOrder order(reply, JsonOrder::Reply::Sensor);
        endpoint->sendJson(reply);
    }

    std::unique_lock<std::recursive_mutex> w_RealSense::lockDeviceForWork() const
    {
        // Only outer worker/jsonCmd entrypoints use admission. A waiter holds
        // it until the current frame releases the device, preventing the frame
        // loop from immediately reacquiring an unfair mutex when over budget.
        // Nested config/open/close calls use the recursive device mutex directly.
        std::lock_guard<std::mutex> admission(m_deviceAdmission);
        return std::unique_lock<std::recursive_mutex>(m_deviceMutex);
    }

    json w_RealSense::configValues() const
    {
        std::lock_guard<std::recursive_mutex> lock(m_deviceMutex);
        std::lock_guard<std::mutex> previewLock(m_imuPreviewMutex);
        return {{"sn", m_sn},
                {"devFPS", m_devFPS},
                {"devFPSD", m_devFPSD},
                {"accelFPS", m_accelFPS},
                {"gyroFPS", m_gyroFPS},
                {"tOutMs", m_tOutMs},
                {"vSizeRGB", {m_vSizeRGB.x(), m_vSizeRGB.y()}},
                {"vSizeD", {m_vSizeD.x(), m_vSizeD.y()}},
                {"vRangeD", {m_vRangeD.x(), m_vRangeD.y()}},
                {"dOfs", m_dOfs},
                {"bRGB", m_bRGB},
                {"bDepth", m_bDepth},
                {"bIR", m_bIR},
                {"bIMU", m_bIMU},
                {"bIMUPreview", m_bIMUPreview},
                {"bPCL", m_bPCL},
                {"bPCLRGB", m_bPCLRGB},
                {"bAlign", m_bAlign},
                {"bDecimation", m_bDecimation},
                {"bSpatial", m_bSpatial},
                {"bTemporal", m_bTemporal},
                {"bHoleFilling", m_bHoleFilling},
                {"bThreshold", m_bThreshold},
                {"sensorOptions", m_sensorOptions}};
    }

    static json streamControl(const json::const_iterator &entry)
    {
        const auto &fieldValue = entry.value();
        json field = {{"key", entry.key()},
                      {"category", "Streams and point cloud"},
                      {"nullable", false},
                      {"restart", true},
                      {"type", streamFieldType(fieldValue, entry)}};
        if (entry.key() == "bIMUPreview")
        {
            field["label"] = "Enable IMU preview";
            field["category"] = "IMU preview";
            field["restart"] = false;
            field["description"] =
                "Enable viewer orientation fusion and IMU snapshots. "
                "Raw IMU capture continues independently.";
        }
        if (fieldValue.is_number_integer())
        {
            field["min"] = (entry.key() == "accelFPS" || entry.key() == "gyroFPS") ? 0 : 1;
            field["max"] = entry.key() == "tOutMs" ? 60000 : 2000;
        }
        return field;
    }

    json w_RealSense::controlSchema()
    {
        std::lock_guard<std::recursive_mutex> lock(m_deviceMutex);
        json schema = json::array();
        const json values = configValues();
        // Keep the serial number first in the stream controls.
        const string serialKey = "sn";
        const auto serial = values.find(serialKey);
        if (serial != values.end())
        {
            schema.push_back(streamControl(serial));
        }
        for (auto entry = values.begin(); entry != values.end(); ++entry)
        {
            if (entry == serial || entry.key() == "sensorOptions")
            {
                continue;
            }
            schema.push_back(streamControl(entry));
        }
        auto targets = optionTargets();
        for (const auto &domain : m_sensorOptions.items())
        {
            for (const auto &entry : domain.value().items())
            {
                auto target = targets.find(domain.key());
                json field = {{"key", entry.key()},
                              {"type", "float"},
                              {"nullable", true},
                              {"supported", false}};
                if (target != targets.end() &&
                    target->second.supports(realsense::optionId(entry.key())))
                {
                    try
                    {
                        field = realsense::optionSchema(
                            target->second, realsense::optionId(entry.key()));
                    }
                    catch (const std::exception &cause)
                    {
                        field["note"] = cause.what();
                    }
                }
                if (m_preStreamWritable.count(domain.key() + "." + entry.key()))
                {
                    field["readOnly"] = false;
                }
                field["domain"] = domain.key();
                field["category"] = domain.key();
                field["restart"] = true;
                schema.push_back(field);
            }
        }
        return schema;
    }

    json w_RealSense::imuValues() const
    {
        // Called with the device lock held; SDK callbacks only take the preview
        // gate. Disabled previews never invoke the preview object, and reading
        // snapshots never consumes the d_IMUStream used by SLAM.
        std::lock_guard<std::mutex> previewLock(m_imuPreviewMutex);
        IMUPreview::Snapshot sample;
        if (m_bIMUPreview)
        {
            sample = m_imuPreview.snapshot();
        }
        const uint64_t now = steadyNs();
        const bool available = m_bIMUPreview && m_bOpened && m_bIMU && sample.m_tGyro &&
                               sample.m_tAcc &&
                               fresh(now, m_lastGyro.load()) &&
                               fresh(now, m_lastAccel.load());
        return {{"enabled", m_bIMU},
                {"previewEnabled", m_bIMUPreview},
                {"deviceOpen", m_bOpened},
                {"available", available},
                // Strings preserve capture-clock nanoseconds beyond JS integer precision.
                {"tGyro", std::to_string(sample.m_tGyro)},
                {"tAcc", std::to_string(sample.m_tAcc)},
                {"tFusion", std::to_string(sample.m_tFusion)},
                {"gyro", {sample.m_gyro.x(), sample.m_gyro.y(), sample.m_gyro.z()}},
                {"acc", {sample.m_acc.x(), sample.m_acc.y(), sample.m_acc.z()}},
                {"quaternion",
                 {sample.m_quaternion.w(), sample.m_quaternion.x(), sample.m_quaternion.y(),
                  sample.m_quaternion.z()}},
                {"rpy", {sample.m_rpy.x(), sample.m_rpy.y(), sample.m_rpy.z()}},
                {"fusion", m_bIMUPreview},
                {"orientationValid", available && sample.m_orientationValid}};
    }

    bool w_RealSense::applyConfig(const json &patch, bool live, json &errors)
    {
        std::lock_guard<std::recursive_mutex> lock(m_deviceMutex);
        errors = json::object();
        if (!patch.is_object())
        {
            errors["config"] = "Expected an object";
            return false;
        }
        const json before = configValues();
        json next = before;
        // rs2::options is a non-owning view. Retain the sensor/filter owners
        // through close/reopen and rollback so their option handles stay valid.
        const auto sensorsBefore = m_sensors;
        const auto decimationBefore = m_decimation;
        const auto spatialBefore = m_spatial;
        const auto temporalBefore = m_temporal;
        const auto holeFillingBefore = m_holeFilling;
        const auto thresholdBefore = m_threshold;
        auto targets = optionTargets();
        const std::set<string> domains = {"depth", "color", "motion", "decimation",
                                          "spatial", "temporal", "holeFilling", "threshold"};
        for (const auto &entry : patch.items())
        {
            const auto &key = entry.key();
            const auto &settingValue = entry.value();
            try
            {
                if (!before.contains(key))
                {
                    throw std::invalid_argument("Unknown parameter");
                }
                if (key == "sensorOptions")
                {
                    if (!settingValue.is_object())
                    {
                        throw std::invalid_argument("Expected an object of option domains");
                    }
                    for (const auto &domain : settingValue.items())
                    {
                        if (!domains.count(domain.key()) || !domain.value().is_object())
                        {
                            throw std::invalid_argument(
                                "Unknown domain or invalid options: " + domain.key());
                        }
                        for (const auto &opt : domain.value().items())
                        {
                            const string path = domain.key() + "." + opt.key();
                            try
                            {
                                const auto id = realsense::optionId(opt.key());
                                if (id == RS2_OPTION_COUNT)
                                {
                                    throw std::invalid_argument("Unknown SDK option");
                                }
                                if (!opt.value().is_null())
                                {
                                    if (!opt.value().is_number() && !opt.value().is_boolean() &&
                                        !opt.value().is_string() && !opt.value().is_array())
                                    {
                                        throw std::invalid_argument(
                                            "Expected a number, boolean, string, rectangle array or null");
                                    }
                                    auto target = targets.find(domain.key());
                                    if (target != targets.end())
                                    {
                                        realsense::validateOption(target->second, id, opt.value(),
                                            !m_preStreamWritable.count(path));
                                    }
                                    else if (live && m_bOpened)
                                    {
                                        throw std::invalid_argument("Sensor is unavailable");
                                    }
                                }
                                next[key][domain.key()][opt.key()] = opt.value();
                            }
                            catch (const std::exception &cause)
                            {
                                errors[path] = cause.what();
                            }
                        }
                    }
                    continue;
                }
                if (before[key].is_boolean() && !settingValue.is_boolean())
                {
                    throw std::invalid_argument("Expected a boolean");
                }
                if (before[key].is_string() && !settingValue.is_string())
                {
                    throw std::invalid_argument("Expected a string");
                }
                if (before[key].is_number_integer())
                {
                    const int minimum = key == "accelFPS" || key == "gyroFPS" ? 0 : 1;
                    const int maximum = key == "tOutMs" ? 60000 : 2000;
                    if (!settingValue.is_number_integer() || settingValue.get<double>() < minimum ||
                        settingValue.get<double>() > maximum)
                    {
                        throw std::invalid_argument("Integer outside supported bounds");
                    }
                }
                if (key == "dOfs" &&
                    (!settingValue.is_number() || !std::isfinite(settingValue.get<float>())))
                {
                    throw std::invalid_argument("Expected a finite distance");
                }
                if (before[key].is_array())
                {
                    if (!settingValue.is_array() || settingValue.size() != 2)
                    {
                        throw std::invalid_argument("Expected two numbers");
                    }
                    for (const auto &n : settingValue)
                    {
                        if (!n.is_number() || !std::isfinite(n.get<float>()))
                        {
                            throw std::invalid_argument("Expected finite numbers");
                        }
                        if (key != "vRangeD" && (!n.is_number_integer() || n.get<double>() < 1 ||
                                                    n.get<double>() > 16384))
                        {
                            throw std::invalid_argument("Invalid image dimensions");
                        }
                    }
                    if (key == "vRangeD" &&
                        (settingValue[0].get<double>() < 0 ||
                         settingValue[1].get<double>() <= settingValue[0].get<double>()))
                    {
                        throw std::invalid_argument("Expected 0 <= minimum < maximum");
                    }
                }
                next[key] = settingValue;
            }
            catch (const std::exception &cause)
            {
                errors[key] = cause.what();
            }
        }
        if (!next["bRGB"].get<bool>() &&
            (next["bAlign"].get<bool>() || next["bPCLRGB"].get<bool>()))
        {
            errors["bRGB"] = "RGB is required for alignment or colored points";
        }
        if (!next["bDepth"].get<bool>() &&
            (next["bAlign"].get<bool>() || next["bPCL"].get<bool>() || next["bPCLRGB"].get<bool>()))
        {
            errors["bDepth"] = "Depth is required for alignment or point clouds";
        }
        if (!next["bRGB"].get<bool>() && !next["bDepth"].get<bool>() && !next["bIR"].get<bool>() &&
            !next["bIMU"].get<bool>())
        {
            errors["config"] = "Enable at least one stream";
        }
        if (!errors.empty())
        {
            return false;
        }
        if (before == next)
        {
            return true;
        }
        json hardwareNext = next;
        hardwareNext["bIMUPreview"] = before.at("bIMUPreview");
        const bool reopen = live && m_bOpened && hardwareNext != before;
        json hardwareBefore = json::object();
        if (reopen)
        {
            for (auto &target : targets)
            {
                for (auto id : target.second.get_supported_options())
                {
                    try
                    {
                        if (!target.second.is_option_read_only(id) ||
                            m_preStreamWritable.count(
                                target.first + "." + realsense::optionName(id)))
                        {
                            hardwareBefore[target.first][realsense::optionName(id)] =
                                realsense::optionValue(target.second, id);
                        }
                    }
                    catch (const std::exception &)
                    {
                    } // Volatile/unavailable telemetry is not restorable.
                }
            }
            close();
        }
        setConfigValues(next);
        // Reopen for hardware changes: some SDK options are only writable before
        // streaming. A failed profile or option rolls back the requested config.
        if (reopen && !open())
        {
            errors["device"] = m_lastError;
            setConfigValues(before);
            // open() has released stream ownership; restore values changed by
            // earlier setters before reapplying the original requested config.
            for (auto &target : targets)
            {
                if (!hardwareBefore.contains(target.first))
                {
                    continue;
                }
                const auto &saved = hardwareBefore[target.first];
                vector<string> keys;
                for (const auto &option : saved.items())
                {
                    keys.push_back(option.key());
                }
                std::stable_sort(keys.begin(), keys.end(),
                    [&saved](const string &left, const string &right)
                    {
                        return optionPriority(left, saved[left]) <
                                            optionPriority(right, saved[right]);
                    });
                for (const auto &key : keys)
                {
                    restoreOption(hardwareBefore, target, errors, key);
                }
            }
            if (!open())
            {
                errors["rollback"] = m_lastError;
            }
            return false;
        }
        return true;
    }

    void w_RealSense::setConfigValues(const json &config)
    {
        m_sn = config.at("sn").get<string>();
        m_devFPS = config.at("devFPS");
        m_devFPSD = config.at("devFPSD");
        m_accelFPS = config.at("accelFPS");
        m_gyroFPS = config.at("gyroFPS");
        m_tOutMs = config.at("tOutMs");
        m_vSizeRGB =
            Vector2i(config.at("vSizeRGB")[0].get<int>(), config.at("vSizeRGB")[1].get<int>());
        m_vSizeD = Vector2i(config.at("vSizeD")[0].get<int>(), config.at("vSizeD")[1].get<int>());
        m_vRangeD =
            Vector2f(config.at("vRangeD")[0].get<float>(), config.at("vRangeD")[1].get<float>());
        m_dOfs = config.at("dOfs");
        m_bRGB = config.at("bRGB");
        m_bDepth = config.at("bDepth");
        m_bIR = config.at("bIR");
        m_bIMU = config.at("bIMU");
        m_bPCL = config.at("bPCL");
        m_bPCLRGB = config.at("bPCLRGB");
        m_bAlign = config.at("bAlign");
        m_bDecimation = config.at("bDecimation");
        m_bSpatial = config.at("bSpatial");
        m_bTemporal = config.at("bTemporal");
        m_bHoleFilling = config.at("bHoleFilling");
        m_bThreshold = config.at("bThreshold");
        m_sensorOptions = config.at("sensorOptions");
        std::lock_guard<std::mutex> previewLock(m_imuPreviewMutex);
        const bool enablePreview = config.at("bIMUPreview");
        if (enablePreview && !m_bIMUPreview)
        {
            m_bIMUPreview = true;
            m_imuPreview.reset();
        }
        else
        {
            m_bIMUPreview = enablePreview;
        }
    }

    void w_RealSense::discoverOptions()
    {
        for (auto &target : optionTargets())
        {
            for (auto option : target.second.get_supported_options())
            {
                const string key = realsense::optionName(option);
                try
                {
                    if (!target.second.is_option_read_only(option))
                    {
                        m_preStreamWritable.insert(target.first + "." + key);
                    }
                }
                catch (const std::exception &)
                {
                }
                if (!m_sensorOptions.contains(target.first))
                {
                    m_sensorOptions[target.first] = json::object();
                }
                if (!m_sensorOptions[target.first].contains(key))
                {
                    m_sensorOptions[target.first][key] = nullptr;
                }
            }
        }
    }

    void w_RealSense::applyOptions()
    {
        auto targets = optionTargets();
        for (const auto &domain : m_sensorOptions.items())
        {
            // Disable automatic modes before manual values: toggling auto off
            // can restore the camera's cached exposure. Enable auto modes last.
            vector<string> keys;
            for (const auto &entry : domain.value().items())
            {
                if (!entry.value().is_null())
                {
                    keys.push_back(entry.key());
                }
            }
            std::stable_sort(keys.begin(), keys.end(),
                [&domain](const string &left, const string &right)
                {
                    return optionPriority(left, domain.value()[left]) <
                                        optionPriority(right, domain.value()[right]);
                });
            for (const auto &key : keys)
            {
                try
                {
                    auto target = targets.find(domain.key());
                    if (target == targets.end())
                    {
                        throw std::invalid_argument("Sensor is unavailable on this device");
                    }
                    realsense::setOption(target->second, realsense::optionId(key),
                                         domain.value()[key]);
                }
                catch (const std::exception &cause)
                {
                    throw std::runtime_error(domain.key() + "." + key + ": " + cause.what());
                }
            }
        }
    }

    std::map<string, rs2::options> w_RealSense::optionTargets()
    {
        std::map<string, rs2::options> targets;
        for (const auto &entry : m_sensors)
        {
            targets.emplace(entry.first, entry.second);
        }
        targets.emplace("decimation", m_decimation);
        targets.emplace("spatial", m_spatial);
        targets.emplace("temporal", m_temporal);
        targets.emplace("holeFilling", m_holeFilling);
        targets.emplace("threshold", m_threshold);
        return targets;
    }

    void w_RealSense::receiveFrame(rs2::frame frame)
    {
        // SDK callbacks may run on different sensor threads. Never acquire the
        // device mutex here: stop() holds it while joining SDK callbacks.
        try
        {
            if (auto motion = frame.as<rs2::motion_frame>())
            {
                const auto sample = motion.get_motion_data();
                const uint64_t stamp = frameNs(motion);
                if (motion.get_profile().stream_type() == RS2_STREAM_ACCEL)
                {
                    m_lastAccel = steadyNs();
                    ++m_nAccel;
                    if (m_pIMUout)
                    {
                        m_pIMUout->addAcc({sample.x, sample.y, sample.z}, stamp);
                    }
                    std::lock_guard<std::mutex> previewLock(m_imuPreviewMutex);
                    if (m_bIMUPreview)
                    {
                        m_imuPreview.addAcc({sample.x, sample.y, sample.z}, stamp);
                    }
                }
                else if (motion.get_profile().stream_type() == RS2_STREAM_GYRO)
                {
                    m_lastGyro = steadyNs();
                    ++m_nGyro;
                    if (m_pIMUout)
                    {
                        m_pIMUout->addGyro({sample.x, sample.y, sample.z}, stamp);
                    }
                    std::lock_guard<std::mutex> previewLock(m_imuPreviewMutex);
                    if (m_bIMUPreview)
                    {
                        m_imuPreview.addGyro({sample.x, sample.y, sample.z}, stamp);
                    }
                }
            }
            else if (auto frames = frame.as<rs2::frameset>())
            {
                m_lastVideo = steadyNs();
                ++m_nVideo;
                m_frames.enqueue(std::move(frames));
            }
        }
        catch (const std::exception &cause)
        {
            LOG_E(string("RealSense callback: ") + cause.what());
        }
    }

    void w_RealSense::processFrames(rs2::frameset frames)
    {
        rs2::frame color = frames.get_color_frame();
        rs2::frame depth = frames.get_depth_frame();
        Mat rgb;
        if (color)
        {
            const auto video = color.as<rs2::video_frame>();
            rgb = Mat(video.get_height(), video.get_width(), CV_8UC3,
                      const_cast<void *>(color.get_data()), video.get_stride_in_bytes());
            if (m_pRGBout)
            {
                m_pRGBout->set(rgb, frameNs(color));
            }
        }
        if (m_bIR && m_pIRout)
        {
            if (auto ir = frames.get_infrared_frame(1))
            {
                Mat pixels(ir.get_height(), ir.get_width(), CV_8UC1,
                           const_cast<void *>(ir.get_data()), ir.get_stride_in_bytes());
                m_pIRout->set(pixels, frameNs(ir));
            }
        }
        if (!depth)
        {
            return;
        }
        if (m_bDecimation)
        {
            depth = m_decimation.process(depth);
        }
        if (m_bThreshold)
        {
            depth = m_threshold.process(depth);
        }
        if (m_bSpatial)
        {
            depth = m_spatial.process(depth);
        }
        if (m_bTemporal)
        {
            depth = m_temporal.process(depth);
        }
        if (m_bHoleFilling)
        {
            depth = m_holeFilling.process(depth);
        }
        const uint64_t stamp = frameNs(depth);
        // Generate points in the depth optical frame regardless of display
        // alignment, then apply the optional output transform in updatePC.
        updatePC(depth, color, rgb, stamp);
        if (m_bAlign && color)
        {
            // Keep display alignment and point clouds on the same filtered
            // measurement. A composite frame retains the original color and
            // replaces only depth, including the decimated camera intrinsics.
            rs2::filter compose(
                [depth, color](rs2::frame, rs2::frame_source &source)
                {
                    source.frame_ready(source.allocate_composite_frame({depth, color}));
                });
            depth = m_align.process(compose.process(frames).as<rs2::frameset>()).get_depth_frame();
        }
        const auto video = depth.as<rs2::video_frame>();
        Mat raw(video.get_height(), video.get_width(), CV_16UC1,
                const_cast<void *>(depth.get_data()), video.get_stride_in_bytes());
        Mat distance;
        raw.convertTo(distance, CV_32FC1, depth.as<rs2::depth_frame>().get_units(), m_dOfs);
        distance.setTo(0, raw == 0);
        if (m_pDout)
        {
            m_pDout->set(distance, stamp);
        }
        if (!rgb.empty())
        {
            if (m_pRGBDout)
            {
                m_pRGBDout->set(rgb, distance, stamp);
            }
            if (m_bAlign && m_pRGBDToRGBout)
            {
                m_pRGBDToRGBout->set(rgb, distance, stamp);
            }
        }
    }

    void w_RealSense::updatePC(const rs2::frame &depth, const rs2::frame &color, const Mat &rgb,
                               uint64_t stamp)
    {
        if (!m_pPCLout || (!m_bPCL && !m_bPCLRGB))
        {
            return;
        }
        if (m_bPCLRGB && color)
        {
            m_pointcloud.map_to(color);
        }
        const rs2::points points = m_pointcloud.calculate(depth);
        const auto *vertices = points.get_vertices();
        const auto *uvs = points.get_texture_coordinates();
        vector<GEOMETRY_POINT> cloud;
        cloud.reserve(points.size());
        for (size_t pointIdx = 0; pointIdx < points.size(); ++pointIdx)
        {
            const auto &vertex = vertices[pointIdx];
            if (!std::isfinite(vertex.x) || !std::isfinite(vertex.y) || !std::isfinite(vertex.z) ||
                vertex.z <= 0)
            {
                continue;
            }
            const float z = vertex.z + m_dOfs;
            if (z <= 0 || z < m_vRangeD.x() || z > m_vRangeD.y())
            {
                continue;
            }
            Vector3f point(vertex.x * z / vertex.z, vertex.y * z / vertex.z, z);
            Vector3f color(1, 1, 1);
            if (m_bPCLRGB && !rgb.empty())
            {
                const auto &uv = uvs[pointIdx];
                if (std::isfinite(uv.u) && std::isfinite(uv.v) && uv.u >= 0 && uv.u < 1 &&
                    uv.v >= 0 && uv.v < 1)
                {
                    const Vec3b pixel = rgb.at<Vec3b>(static_cast<int>(uv.v * rgb.rows),
                                                      static_cast<int>(uv.u * rgb.cols));
                    color = Vector3f(pixel[2], pixel[1], pixel[0]) / 255.0f;
                }
            }
            cloud.push_back({point, color, stamp});
        }
        transformPCL(cloud);
        m_pPCLout->set(cloud, stamp);
    }

    void w_RealSense::update()
    {
        while (m_pT->bRun())
        {
            bool retry = false;
            {
                auto lock = lockDeviceForWork();
                if (!m_bOpened)
                {
                    retry = !open();
                }
                else
                {
                    const uint64_t now = steadyNs();
                    const uint64_t timeout = static_cast<uint64_t>(m_tOutMs) * kNsPerMs;
                    // A callback can publish a newer time after 'now' is read.
                    // Guard subtraction so that race cannot underflow into a timeout.
                    if (((m_bRGB || m_bDepth || m_bIR) &&
                         expired(now, timeout, m_lastVideo.load())) ||
                        (m_bIMU && (expired(now, timeout, m_lastAccel.load()) ||
                                    expired(now, timeout, m_lastGyro.load()))))
                    {
                        m_lastError = "Camera stream timed out";
                        LOG_E(m_lastError);
                        close();
                        retry = true;
                    }
                }
            }
            if (retry)
            {
                m_pT->sleepT(kNsPerSec);
            }
            m_pT->autoFPS();
        }
    }

    void w_RealSense::updateTPP()
    {
        while (m_pTpp->bRun())
        {
            {
                auto lock = lockDeviceForWork();
                rs2::frameset frames;
                if (m_bOpened && m_frames.poll_for_frame(&frames))
                {
                    try
                    {
                        processFrames(std::move(frames));
                    }
                    catch (const std::exception &cause)
                    {
                        LOG_E(string("RealSense processing: ") + cause.what());
                    }
                }
            }
            m_pTpp->autoFPS();
        }
    }
}
