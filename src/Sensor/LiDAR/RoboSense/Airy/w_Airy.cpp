#include "w_Airy.h"
#include "../../../../Instance/JsonOrder.h"
#include "../../../../Protocol/w_JSONBase.h"

#include <poll.h>
#include <limits>

namespace kai
{
    namespace
    {
        bool validIP(const json &value)
        {
            in_addr address{};
            return value.is_string() &&
                   inet_pton(AF_INET, value.get<string>().c_str(), &address) == 1;
        }

        int openUDP(const string &bindIP, int port, int bufferBytes, string &error)
        {
            const int fd = socket(AF_INET, SOCK_DGRAM, 0);
            if (fd < 0)
            {
                error = "UDP socket: " + string(strerror(errno));
                return -1;
            }
            int reuse = 1;
            if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0 ||
                setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &bufferBytes, sizeof(bufferBytes)) < 0 ||
                fcntl(fd, F_SETFL, O_NONBLOCK) < 0)
            {
                error = "UDP socket options: " + string(strerror(errno));
                close(fd);
                return -1;
            }
            sockaddr_in address{};
            address.sin_family = AF_INET;
            address.sin_port = htons(static_cast<uint16_t>(port));
            inet_pton(AF_INET, bindIP.c_str(), &address.sin_addr);
            if (bind(fd, reinterpret_cast<sockaddr *>(&address), sizeof(address)) < 0)
            {
                error = "Bind " + bindIP + ":" + std::to_string(port) + ": " + strerror(errno);
                close(fd);
                return -1;
            }
            return fd;
        }

        // Device settings are observed through DIFOP. The Airy sensor's web
        // interface is the documented configuration interface, not DIFOP input.
        constexpr std::pair<const char *, const char *> kDeviceFields[] = {
            {"deviceSensorIP", "sensorIp"},
            {"deviceDestinationIP", "destinationIp"},
            {"deviceMAC", "mac"},
            {"deviceMSOPPort", "msopPort"},
            {"deviceDIFOPPort", "difopPort"},
            {"deviceRPM", "rpm"},
            {"deviceMotorSpeed", "motorSpeed"},
            {"deviceReturnMode", "returnMode"},
            {"deviceTimeMode", "timeMode"},
            {"deviceTimeStatus", "timeStatus"},
            {"deviceSerial", "serial"},
            {"deviceMainFirmware", "mainFirmware"},
            {"deviceBaseFirmware", "baseFirmware"},
            {"deviceAppFirmware", "appFirmware"},
            {"deviceMotorFirmware", "motorFirmware"},
            {"deviceInstallMode", "installMode"},
            {"deviceFOVStart", "fovStart"},
            {"deviceFOVEnd", "fovEnd"},
            {"deviceMainVoltage", "mainVoltage"},
            {"deviceInputVoltage", "inputVoltage"},
            {"deviceBaseVoltage", "baseVoltage"},
            {"deviceTemperature", "temperatureC"},
            {"deviceIMUQuaternion", "imuQuaternion"},
            {"deviceIMUTranslation", "imuTranslation"},
            {"deviceIMUCalibrationValid", "imuCalibrationValid"}};
    }

    w_Airy::w_Airy()
    {
        m_config = {{"deviceIP", "192.168.1.200"},
                    {"bindIP", "0.0.0.0"},
                    {"msopPort", 6699},
                    {"difopPort", 7788},
                    {"imuPort", 6688},
                    {"receiveBufferBytes", 4194304},
                    {"tOutSec", 3},
                    {"bReflectivity", true},
                    {"bIMUOutput", true},
                    {"bIMUPreview", false},
                    {"bUseSensorTime", true},
                    {"vRangeD", {0.1, 60.0}},
                    {"vColorDefault", {1.0, 1.0, 1.0}}};
    }

    w_Airy::~w_Airy()
    {
        stop();
    }

    bool w_Airy::loadConfig()
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        IF_F(!w_ModuleBase::loadConfig());
        json patch = json::object();
        json errors;
        for (const auto &field : m_config.items())
        {
            if (m_pJ->contains(field.key()))
            {
                patch[field.key()] = m_pJ->at(field.key());
            }
        }
        if (!applyConfig(patch, false, errors))
        {
            LOG_E(JsonOrder::dumpErrors(errors, "w_Airy"));
            return false;
        }
        return true;
    }

    bool w_Airy::saveConfig(bool bExport)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        IF_F(!w_ModuleBase::saveConfig(false));
        m_pJ->update(m_config);
        return !bExport || m_pJcfg->saveToFile();
    }

    bool w_Airy::link(InstanceMgr *pM)
    {
        IF_F(!w_ModuleBase::link(pM));

        string tfName;
        jKv(*m_pJ, "w_TransformRigid", tfName);
        m_pTf =
            dynamic_cast<w_TransformRigid *>(static_cast<w_ModuleBase *>(pM->findModule(tfName)));
        IF_Le_F(!tfName.empty() && !m_pTf, "w_TransformRigid not found: " + tfName);

        string name;
        jKv(*m_pJ, "d_PCLStreamOut", name);
        m_pPCLout =
            dynamic_cast<d_PCLStream *>(static_cast<d_DataObjBase *>(pM->findDataObject(name)));
        IF_Le_F(!m_pPCLout, "d_PCLStreamOut not found: " + name);
        name.clear();
        jKv(*m_pJ, "d_IMUStreamOut", name);
        m_pIMUout =
            dynamic_cast<d_IMUStream *>(static_cast<d_DataObjBase *>(pM->findDataObject(name)));
        IF_Le_F(!name.empty() && !m_pIMUout, "d_IMUStreamOut not found: " + name);
        return true;
    }

    bool w_Airy::check()
    {
        return m_pPCLout && w_ModuleBase::check();
    }

    bool w_Airy::start()
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        if (!check())
        {
            return false;
        }
        if (m_started)
        {
            return true;
        }
        resetSensor(true);
        m_started = true;
        m_lastError.clear();
        if (m_pT->startThread(getUpdate, this))
        {
            return true;
        }
        m_started = false;
        closeSockets();
        m_lastError = "Could not start Airy receive thread";
        return false;
    }

    void w_Airy::stop()
    {
        // Do not hold the state lock while joining a worker that needs it.
        if (m_pT)
        {
            m_pT->stop();
            m_pT->join();
        }
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        closeSockets();
        m_started = false;
        m_haveSequence = false;
        m_havePacket = false;
        resetIMUPreview();
    }

    void w_Airy::console(void *pConsole)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        w_ModuleBase::console(pConsole);
        if (pConsole)
        {
            static_cast<w_Console *>(pConsole)->addMsg(
                "Airy " + statusValues().at("state").get<string>() +
            " " + m_selectedIP +
                " points=" + std::to_string(m_points) + " " + m_lastError);
        }
    }

    void w_Airy::jsonCmd(const json &request, void *pJSONBase)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        auto *endpoint = static_cast<w_JSONBase *>(pJSONBase);
        if (!endpoint || !request.is_object() || !request.contains("cmd") ||
            !request.at("cmd").is_string())
        {
            return;
        }
        const string command = request.at("cmd");
        const bool set = command == "setConfig" || command == "config.set";
        const bool save = command == "saveConfig" || command == "config.save";
        if (!set && !save && command != "getConfig" && command != "config.get" &&
            command != "config.schema" && command != "status" && command != "getIMU")
        {
            return;
        }
        json reply = {{"cmd", command}, {"module", getName()}, {"bSuccess", true}};
        if (request.contains("requestId"))
        {
            reply["requestId"] = request.at("requestId");
        }
        try
        {
            if (command == "getIMU")
            {
                reply.update(imuValues());
                endpoint->sendJson(reply);
                return;
            }
            if (set)
            {
                json errors;
                reply["bSuccess"] = applyConfig(request.value("config", json()), true, errors);
                reply["errors"] = errors;
            }
            else if (save)
            {
                reply["bSuccess"] = saveConfig(true);
            }
            reply["config"] = configValues();
            reply["schema"] = controlSchema();
            reply["status"] = statusValues();
            reply["deviceOpen"] = reply["status"]["deviceOpen"];
            if (!m_lastError.empty())
            {
                reply["error"] = m_lastError;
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

    void w_Airy::clear()
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        m_haveSequence = false;
        m_havePacket = false;
        if (m_pPCLout)
        {
            m_pPCLout->clear();
        }
        if (m_pIMUout)
        {
            m_pIMUout->clear();
        }
        m_lastIMUStamp = 0;
        resetIMUPreview();
    }

    json w_Airy::configValues() const
    {
        json values = m_config;
        for (const auto &field : kDeviceFields)
        {
            values[field.first] = m_observed.value(field.second, json());
        }
        return values;
    }

    json w_Airy::controlSchema() const
    {
        json schema = json::object();
        schema["deviceIP"] = {
            {"type", "string"},
            {"label", "LiDAR source IPv4"},
            {"category", "Network"},
            {"description",
                "192.168.1.200 is the factory address; 0.0.0.0 accepts the first valid Airy sender. This is a host filter and does not change the sensor address."}};
        schema["bindIP"] = {{"type", "string"}, {"label", "Host bind IPv4"},
            {"category", "Network"},
            {"description",
                "0.0.0.0 listens on all host interfaces. The host must own the LiDAR destination address (factory default 192.168.1.102)."}};
        for (const char *key : {"msopPort", "difopPort", "imuPort"})
        {
            schema[key] = {{"type", "integer"},
                {"label", key == string("msopPort") ? "Host MSOP UDP port"
                          : key == string("difopPort") ? "Host DIFOP UDP port"
                                                       : "Host IMU UDP port (0 disables)"},
                {"category", "Network"}, {"min", key == string("imuPort") ? 0 : 1}, {"max", 65535},
                {"description", "Host listen port; does not change the sensor destination port."}};
        }
        schema["receiveBufferBytes"] = {
            {"type", "integer"},
            {"label", "UDP receive buffer (bytes)"},
            {"category", "Network"},
            {"min", 65536},
            {"max", 67108864},
            {"description", "Requested socket buffer; the operating system may cap this value."}};
        schema["tOutSec"] = {{"type", "integer"},
                             {"label", "Disconnect timeout (s)"},
                             {"category", "Network"},
                             {"min", 1},
                             {"max", 120}};
        schema["bReflectivity"] = {
            {"type", "bool"}, {"label", "Reflectivity coloring"}, {"category", "Point cloud"}};
        schema["bIMUOutput"] = {
            {"type", "bool"},
            {"label", "Publish raw IMU samples"},
            {"category", "IMU"},
            {"description",
                "Publish accelerometer and gyroscope values in SI units in the raw IMU axes; no orientation fusion or LiDAR extrinsic transform is applied."}};
        schema["bIMUPreview"] = {{"type", "bool"}, {"label", "Enable IMU preview"},
            {"category", "IMU"},
            {"description",
                "Run viewer-only orientation fusion. Disabled by default to save CPU; raw IMU publication is independent."}};
        schema["bUseSensorTime"] = {{"type", "bool"}, {"label", "Use sensor timestamps"},
            {"category", "Point cloud"},
            {"description",
                "When disabled, timestamp packets with host monotonic receive time, retaining per-point offsets."}};
        schema["vRangeD"] = {{"type", "range"},
                             {"label", "Distance range (m)"},
                             {"category", "Point cloud"},
                             {"length", 2},
                             {"min", 0},
                             {"max", 81.915}};
        schema["vColorDefault"] = {{"type", "array"},
                                   {"label", "Default RGB color"},
                                   {"category", "Point cloud"},
                                   {"length", 3},
                                   {"min", 0},
                                   {"max", 1}};
        for (const auto &field : kDeviceFields)
        {
            schema[field.first] = {
                {"type", "string"},
                {"label", field.second},
                {"category", "Sensor (DIFOP)"}, {"readOnly", true},
                {"description",
                    "Observed sensor value. Configure hardware settings through the Airy built-in web interface; DIFOP is output-only."}};
        }
        return schema;
    }

    json w_Airy::statusValues() const
    {
        const uint64_t now = getTns();
        const uint64_t last = std::max({m_lastMSOP, m_lastDIFOP, m_lastIMU});
        const uint64_t timeout = m_config.at("tOutSec").get<uint64_t>() * kNsPerSec;
        const bool connected = m_started && last && now - last < timeout;
        const bool streaming =
            connected && m_calibration.m_valid && m_lastMSOP && now - m_lastMSOP < timeout;
        const char *stateName = nullptr;
        if (!m_lastError.empty())
        {
            stateName = "error";
        }
        else if (!m_started)
        {
            stateName = "stopped";
        }
        else if (streaming)
        {
            stateName = "streaming";
        }
        else if (connected)
        {
            stateName = m_lastMSOP && !m_calibration.m_valid
                            ? "waiting for calibration"
                                                             : "device information only";
        }
        else
        {
            stateName = last ? "disconnected" : "waiting";
        }
        const string state = stateName;
        return {{"state", state},
                {"deviceOpen", connected},
                {"sourceIP", m_selectedIP},
                {"pointPackets", m_pointPackets},
                {"difopPackets", m_difopPackets},
                {"points", m_points},
                {"calibrationReady", m_calibration.m_valid},
                {"uncalibratedPackets", m_uncalibratedPackets},
                {"imuPackets", m_imuPackets},
                {"imuSamples", m_imuSamples},
                {"imuOutOfOrder", m_imuOutOfOrder},
                {"imu", imuValues()},
                {"lastIMUAgeMs", m_lastIMU ? json((now - m_lastIMU) / kNsPerMs) : json()},
                {"droppedPackets", m_droppedPackets},
                {"invalidPackets", m_invalidPackets},
                {"outOfOrderPackets", m_outOfOrderPackets},
                {"clockResets", m_clockResets},
                {"lastPacketAgeMs", last ? json((now - last) / kNsPerMs) : json()},
                {"lastMSOPAgeMs", m_lastMSOP ? json((now - m_lastMSOP) / kNsPerMs) : json()},
                {"lastDIFOPAgeMs", m_lastDIFOP ? json((now - m_lastDIFOP) / kNsPerMs) : json()},
                {"deviceControlSupported", false},
                {"lastError", m_lastError},
                {"observed", m_observed}};
    }

    bool w_Airy::applyConfig(const json &patch, bool live, json &errors)
    {
        errors = json::object();
        if (!patch.is_object())
        {
            errors["config"] = "Expected an object";
            return false;
        }
        const json schema = controlSchema();
        const json values = configValues();
        json next = m_config;
        for (const auto &field : patch.items())
        {
            if (!schema.contains(field.key()))
            {
                errors[field.key()] = "Unknown parameter";
                continue;
            }
            const json &spec = schema.at(field.key());
            const json &value = field.value();
            if (spec.value("readOnly", false))
            {
                if (value != values.at(field.key()))
                {
                    errors[field.key()] =
                        "Sensor parameter is read-only: use the Airy built-in web interface to configure hardware";
                }
                continue;
            }
            bool valid = true;
            const string type = spec.at("type");
            if (type == "string")
            {
                valid = validIP(value);
            }
            else if (type == "bool")
            {
                valid = value.is_boolean();
            }
            else if (type == "array" || type == "range")
            {
                valid = value.is_array() && value.size() == spec.at("length").get<size_t>();
                if (valid)
                {
                    for (const auto &element : value)
                    {
                        if (!element.is_number() || !std::isfinite(element.get<double>()) ||
                            element.get<double>() < spec.at("min").get<double>() ||
                            element.get<double>() > spec.at("max").get<double>())
                        {
                            valid = false;
                        }
                    }
                }
                if (valid && field.key() == "vRangeD")
                {
                    valid = value[0].get<double>() < value[1].get<double>();
                }
            }
            else
            {
                valid = value.is_number_integer() &&
                        value.get<double>() >= spec.at("min").get<double>() &&
                        value.get<double>() <= spec.at("max").get<double>();
            }
            if (!valid)
            {
                errors[field.key()] = "Invalid type or value outside supported range";
                continue;
            }
            next[field.key()] = value;
        }
        if (next.at("msopPort") == next.at("difopPort"))
        {
            errors["difopPort"] = "MSOP and DIFOP host ports must differ";
        }
        if (next.at("imuPort") != 0 && (next.at("imuPort") == next.at("msopPort") ||
                                        next.at("imuPort") == next.at("difopPort")))
        {
            errors["imuPort"] = "IMU port must differ from MSOP and DIFOP ports";
        }
        if (!errors.empty())
        {
            return false;
        }
        bool networkChanged = false;
        for (const char *key : {"bindIP", "msopPort", "difopPort", "imuPort", "receiveBufferBytes"})
        {
            networkChanged |= next.at(key) != m_config.at(key);
        }
        if (live && m_started && networkChanged)
        {
            string error;
            if (!openSockets(next, error))
            {
                errors["network"] = error;
                return false;
            }
        }
        if (next != m_config)
        {
            if (networkChanged || next.at("deviceIP") != m_config.at("deviceIP"))
            {
                resetSensor(live);
                m_lastError.clear();
            }
            if (live && m_pIMUout && (m_config.at("bUseSensorTime") != next.at("bUseSensorTime") ||
                 m_config.at("bIMUOutput") != next.at("bIMUOutput")))
            {
                m_pIMUout->clear();
            }
            if (m_config.at("bUseSensorTime") != next.at("bUseSensorTime"))
            {
                m_lastIMUStamp = 0;
                resetIMUPreview();
            }
            m_config = next;
        }
        const bool previewEnabled = next.at("bIMUPreview");
        if (m_bIMUPreview != previewEnabled)
        {
            m_bIMUPreview = previewEnabled;
            if (m_bIMUPreview)
            {
                resetIMUPreview();
            }
            else
            {
                m_previewStamp = 0;
                m_haveIMULeveling = false;
            }
        }
        return true;
    }

    bool w_Airy::openSockets(const json &config, string &error)
    {
        const string ip = config.at("bindIP");
        const int buffer = config.at("receiveBufferBytes");
        const int msop = openUDP(ip, config.at("msopPort"), buffer, error);
        if (msop < 0)
        {
            return false;
        }
        const int difop = openUDP(ip, config.at("difopPort"), buffer, error);
        if (difop < 0)
        {
            close(msop);
            return false;
        }
        const int imuPort = config.at("imuPort");
        const int imu = imuPort ? openUDP(ip, imuPort, buffer, error) : -1;
        if (imuPort && imu < 0)
        {
            close(msop);
            close(difop);
            return false;
        }
        closeSockets();
        m_msopSocket = msop;
        m_difopSocket = difop;
        m_imuSocket = imu;
        ++m_socketGeneration;
        return true;
    }

    void w_Airy::closeSockets()
    {
        if (m_msopSocket >= 0)
        {
            close(m_msopSocket);
        }
        if (m_difopSocket >= 0)
        {
            close(m_difopSocket);
        }
        if (m_imuSocket >= 0)
        {
            close(m_imuSocket);
        }
        m_msopSocket = m_difopSocket = m_imuSocket = -1;
        ++m_socketGeneration;
    }

    void w_Airy::update()
    {
        while (m_pT->bRun())
        {
            m_pT->autoFPS();
            if (!m_pT->bRun())
            {
                break;
            }
            pollfd sockets[3]{};
            uint64_t generation;
            bool socketsReady;
            {
                std::lock_guard<std::recursive_mutex> lock(m_mutex);
                if (m_msopSocket < 0)
                {
                    string error;
                    if (openSockets(m_config, error))
                    {
                        m_lastError.clear();
                    }
                    else
                    {
                        if (error != m_lastError)
                        {
                            LOG_E(error);
                        }
                        m_lastError = error;
                    }
                }
                socketsReady = m_msopSocket >= 0;
                sockets[0] = {m_msopSocket, POLLIN, 0};
                sockets[1] = {m_difopSocket, POLLIN, 0};
                sockets[2] = {m_imuSocket, POLLIN, 0};
                generation = m_socketGeneration;
            }
            if (!socketsReady)
            {
                // Retry unavailable interfaces/ports without delaying stop().
                m_pT->sleepT(kNsPerSec);
                continue;
            }
            const int ready = poll(sockets, 3, 10);
            // A timeout already paced the loop; receive() skips sleep when data arrives.
            if (ready == 0)
            {
                m_pT->skipSleep();
            }
            std::lock_guard<std::recursive_mutex> lock(m_mutex);
            // A web configuration update can replace the sockets during poll.
            if (generation != m_socketGeneration)
            {
                continue;
            }
            if (ready < 0 && errno != EINTR)
            {
                m_lastError = "UDP poll: " + string(strerror(errno));
            }
            if (ready > 0)
            {
                // Calibration and IMU must not wait behind the point backlog.
                for (int i : {1, 2, 0})
                {
                    if (sockets[i].revents & POLLIN)
                    {
                        receive(sockets[i].fd, i);
                    }
                    if (sockets[i].revents & (POLLERR | POLLNVAL))
                    {
                        m_lastError = "Airy UDP receive socket error";
                    }
                }
            }
            const uint64_t now = getTns();
            const uint64_t last = std::max({m_lastMSOP, m_lastDIFOP, m_lastIMU});
            if (last && now - last >= m_config.at("tOutSec").get<uint64_t>() * kNsPerSec &&
                !m_timedOut)
            {
                m_timedOut = true;
                m_haveSequence = m_havePacket = false;
                if (m_config.at("deviceIP") == "0.0.0.0")
                {
                    m_selectedIP.clear();
                    m_calibration = airy::Calibration{};
                }
                m_lastIMUStamp = 0;
                resetIMUPreview();
                if (m_pIMUout)
                {
                    m_pIMUout->clear();
                }
            }
        }
    }

    void w_Airy::receive(int fd, int kind)
    {
        for (unsigned packetIdx = 0; packetIdx < 512; ++packetIdx)
        {
            uint8_t bytes[2048];
            sockaddr_in source{};
            socklen_t sourceSize = sizeof(source);
            const ssize_t length = recvfrom(fd, bytes, sizeof(bytes), MSG_TRUNC,
                                            reinterpret_cast<sockaddr *>(&source), &sourceSize);
            if (length < 0)
            {
                if (errno == EINTR)
                {
                    continue;
                }
                if (errno != EAGAIN && errno != EWOULDBLOCK)
                {
                    m_lastError = "UDP receive: " + string(strerror(errno));
                }
                break;
            }
            m_pT->skipSleep();
            char address[INET_ADDRSTRLEN]{};
            inet_ntop(AF_INET, &source.sin_addr, address, sizeof(address));
            const string filter = m_config.at("deviceIP");
            if ((filter != "0.0.0.0" && filter != address) ||
                (!m_selectedIP.empty() && m_selectedIP != address))
            {
                continue;
            }
            string error;
            const uint64_t now = getTns();
            bool valid = false;
            if (length <= static_cast<ssize_t>(sizeof(bytes)))
            {
                if (kind == 0)
                {
                    if (!m_calibration.m_valid &&
                        airy::validMsopHeader(bytes, static_cast<size_t>(length)))
                    {
                        valid = true;
                        ++m_uncalibratedPackets;
                        m_lastMSOP = now;
                    }
                    else
                    {
                        airy::Msop packet;
                        if ((valid = airy::decodeMsop(bytes, static_cast<size_t>(length),
                                                      m_calibration, packet, &error)))
                        {
                            handleMSOP(packet, now);
                        }
                    }
                }
                else if (kind == 1)
                {
                    airy::Difop packet;
                    if ((valid =
                             airy::decodeDifop(bytes, static_cast<size_t>(length), packet, &error)))
                    {
                        handleDIFOP(packet, now);
                    }
                }
                else
                {
                    airy::Imu packet;
                    if ((valid =
                             airy::decodeImu(bytes, static_cast<size_t>(length), packet, &error)))
                    {
                        handleIMU(packet, now);
                    }
                }
            }
            if (!valid)
            {
                ++m_invalidPackets;
                continue;
            }
            m_selectedIP = address;
            m_timedOut = false;
        }
    }

    void w_Airy::handleMSOP(const airy::Msop &packet, uint64_t receivedNs)
    {
        if (!m_calibration.m_valid)
        {
            ++m_uncalibratedPackets;
            return;
        }
        const bool sensorTime = m_config.at("bUseSensorTime");
        const uint64_t packetNs = sensorTime ? packet.m_timestampNs : receivedNs;
        uint32_t maxOffset = 0;
        for (const auto &point : packet.m_points)
        {
            maxOffset = std::max(maxOffset, point.m_offsetNs);
        }
        if (packetNs > std::numeric_limits<uint64_t>::max() - maxOffset)
        {
            ++m_invalidPackets;
            return;
        }
        ++m_pointPackets;
        if (m_lastMSOP && receivedNs > m_lastMSOP && receivedNs - m_lastMSOP >=
            m_config.at("tOutSec").get<uint64_t>() * kNsPerSec)
        {
            m_haveSequence = m_havePacket = false;
        }
        m_lastMSOP = receivedNs;
        const bool clockReset = m_havePacket && m_lastPacketNs > packet.m_timestampNs &&
                                m_lastPacketNs - packet.m_timestampNs >= kNsPerSec;
        if (clockReset)
        {
            m_haveSequence = m_havePacket = false;
            ++m_clockResets;
            m_lastIMUStamp = 0;
            resetIMUPreview();
            if (m_pIMUout)
            {
                m_pIMUout->clear();
            }
        }
        if (m_observed.contains("model") && (m_observed.at("model") != packet.m_model ||
             m_observed.at("msopReturnMode") != packet.m_returnMode))
        {
            m_haveSequence = m_havePacket = false;
        }
        // Sequence and capture-time diagnostics never discard decoded points.
        bool outOfOrder = m_havePacket && packet.m_timestampNs < m_lastPacketNs;
        bool advanceSequence = true;
        if (m_haveSequence && packet.m_sequenceValid)
        {
            // Airy's 32-bit wire field contains a counter modulo 65536.
            const uint32_t delta = (packet.m_sequence - m_lastSequence) & 0xffff;
            if (!delta || delta > 0x8000)
            {
                outOfOrder = true;
                advanceSequence = false;
            }
            else if (delta > 1)
            {
                m_droppedPackets += delta - 1;
            }
        }
        if (outOfOrder)
        {
            ++m_outOfOrderPackets;
        }
        if (advanceSequence)
        {
            m_lastSequence = packet.m_sequence;
            m_haveSequence = packet.m_sequenceValid;
        }
        m_observed["temperatureC"] = packet.m_temperature;
        m_observed["topTemperatureC"] = packet.m_topTemperature;
        m_observed["model"] = packet.m_model;
        m_observed["msopReturnMode"] = packet.m_returnMode;
        m_observed["dualReturn"] = packet.m_dual;
        m_lastPacketNs =
            m_havePacket ? std::max(m_lastPacketNs, packet.m_timestampNs) : packet.m_timestampNs;
        m_havePacket = true;
        const float minimum = m_config.at("vRangeD")[0];
        const float maximum = m_config.at("vRangeD")[1];
        const bool reflectivity = m_config.at("bReflectivity");
        const Vector3f color(m_config.at("vColorDefault")[0], m_config.at("vColorDefault")[1],
                             m_config.at("vColorDefault")[2]);
        const Isometry3f pose = m_pTf ? m_pTf->getPoseCombinedf() : Isometry3f::Identity();
        vector<GEOMETRY_POINT> points;
        points.reserve(packet.m_points.size());
        for (const auto &sample : packet.m_points)
        {
            if (sample.m_range <= 0 || sample.m_range < minimum || sample.m_range > maximum)
            {
                continue;
            }
            GEOMETRY_POINT point;
            point.m_vP = pose * Vector3f(sample.m_x, sample.m_y, sample.m_z);
            point.m_vC = reflectivity ? Vector3f::Constant(sample.m_intensity / 255.0f) : color;
            point.m_tStamp = packetNs + sample.m_offsetNs;
            points.push_back(point);
        }
        m_points += points.size();
        if (m_pPCLout)
        {
            m_pPCLout->add(points);
        }
    }

    void w_Airy::handleDIFOP(const airy::Difop &packet, uint64_t receivedNs)
    {
        ++m_difopPackets;
        m_lastDIFOP = receivedNs;
        m_calibration = packet.m_calibration;
        m_observed.update({{"sensorIp", packet.m_sensorIp},
                           {"destinationIp", packet.m_destinationIp},
                           {"mac", packet.m_mac},
                           {"msopPort", packet.m_msopPort},
                           {"difopPort", packet.m_difopPort},
                           {"rpm", packet.m_rpm},
                           {"motorSpeed", packet.m_motorSpeed},
                           {"serial", packet.m_serial},
                           {"mainFirmware", packet.m_mainFirmware},
                           {"baseFirmware", packet.m_baseFirmware},
                           {"appFirmware", packet.m_appFirmware},
                           {"motorFirmware", packet.m_motorFirmware},
                           {"returnMode", packet.m_returnMode},
                           {"timeMode", packet.m_timeMode},
                           {"timeStatus", packet.m_timeStatus},
                           {"timestampNs", std::to_string(packet.m_timestampNs)},
                           {"mainVoltage", packet.m_mainVoltage},
                           {"inputVoltage", packet.m_inputVoltage},
                           {"baseVoltage", packet.m_baseVoltage},
                           {"temperatureC", packet.m_temperature},
                           {"installMode", packet.m_calibration.m_installMode},
                           {"fovStart", packet.m_calibration.m_fovStart / 100.0},
                           {"fovEnd", packet.m_calibration.m_fovEnd / 100.0},
                           {"imuQuaternion", packet.m_imuQuaternion},
                           {"imuTranslation", packet.m_imuTranslation},
                           {"imuCalibrationValid", packet.m_imuCalibrationValid}});
    }

    void w_Airy::handleIMU(const airy::Imu &packet, uint64_t receivedNs)
    {
        ++m_imuPackets;
        m_lastIMU = receivedNs;
        const uint64_t stamp = std::max<uint64_t>(
            m_config.at("bUseSensorTime").get<bool>() ? packet.m_timestampNs : receivedNs, 1);
        if (m_lastIMUStamp && stamp <= m_lastIMUStamp)
        {
            if (m_lastIMUStamp - stamp < kNsPerSec)
            {
                ++m_imuOutOfOrder;
                return;
            }
            if (m_pIMUout)
            {
                m_pIMUout->clear();
            }
            resetIMUPreview();
            ++m_clockResets;
        }
        m_latestIMU = packet;
        m_lastIMUStamp = stamp;
        const Vector3f gyro(packet.m_angularVelocity[0], packet.m_angularVelocity[1],
                            packet.m_angularVelocity[2]);
        const Vector3f acc(packet.m_acceleration[0], packet.m_acceleration[1],
                           packet.m_acceleration[2]);
        if (m_bIMUPreview)
        {
            if (m_previewStamp && stamp - m_previewStamp > kNsPerSec / 2)
            {
                resetIMUPreview();
            }
            if (!acc.allFinite() || !gyro.allFinite() || !std::isfinite(acc.squaredNorm()) ||
                acc.squaredNorm() < 1e-12f)
            {
                resetIMUPreview();
            }
            else
            {
                if (!m_haveIMULeveling)
                {
                    // Airy's IMU can report gravity along -Z. Start from gravity
                    // instead of Mahony's identity (which cannot correct an exactly
                    // opposite gravity vector). This temporary coordinate rotation
                    // affects only fusion; compose it back into the displayed pose.
                    m_imuLeveling =
                        Quaterniond::FromTwoVectors(acc.cast<double>(), Vector3d::UnitZ());
                    m_haveIMULeveling = true;
                }
                m_imuPreview.addAcc((m_imuLeveling * acc.cast<double>()).cast<float>(), stamp);
                m_imuPreview.addGyro((m_imuLeveling * gyro.cast<double>()).cast<float>(), stamp);
            }
            m_previewStamp = stamp;
        }
        if (!m_config.at("bIMUOutput").get<bool>())
        {
            return;
        }
        // Raw IMU axes are intentionally preserved. DIFOP's extrinsic direction
        // and translation units must be established before an IMU SLAM preset.
        if (m_pIMUout)
        {
            m_pIMUout->addGyro(gyro, stamp);
            m_pIMUout->addAcc(acc, stamp);
        }
        ++m_imuSamples;
    }

    json w_Airy::imuValues() const
    {
        const uint64_t now = getTns();
        const uint64_t last = std::max({m_lastMSOP, m_lastDIFOP, m_lastIMU});
        const bool open =
            m_started && last && now - last < m_config.at("tOutSec").get<uint64_t>() * kNsPerSec;
        const bool rawAvailable = open && m_lastIMU && now - m_lastIMU < kNsPerSec;
        const bool available = m_bIMUPreview && rawAvailable;
        json values = {
            {"enabled", m_config.at("bIMUOutput")},
            {"previewEnabled", m_bIMUPreview},
            {"available", available},
            {"rawAvailable", rawAvailable},
            {"deviceOpen", open},
            {"timestampNs", std::to_string(m_lastIMUStamp)},
            {"sensorTimestampNs", std::to_string(m_latestIMU.m_timestampNs)},
            {"tGyro", std::to_string(m_lastIMUStamp)},
            {"tAcc", std::to_string(m_lastIMUStamp)},
            {"tFusion", "0"},
            {"gyro", m_latestIMU.m_angularVelocity},
            {"acc", m_latestIMU.m_acceleration},
            {"quaternion", {1.0, 0.0, 0.0, 0.0}},
            {"rpy", {0.0, 0.0, 0.0}},
            {"orientationValid", false},
            {"gyroUnits", "rad/s"},
            {"accUnits", "m/s²"},
            {"axes", "raw sensor IMU frame"},
            {"outputRate", m_latestIMU.m_outputRate},
            {"accelRange", m_latestIMU.m_accelRange},
            {"gyroRange", m_latestIMU.m_gyroRange},
            {"temperatureRaw", m_latestIMU.m_temperatureRaw},
            {"fusion", m_bIMUPreview},
            {"orientationFrame", "gravity-aligned preview; yaw is relative and may drift"}};
        if (!m_bIMUPreview)
        {
            return values;
        }
        const auto preview = m_imuPreview.snapshot();
        const Quaterniond orientation = (preview.m_quaternion * m_imuLeveling).normalized();
        const Vector3d rpy = orientation.toRotationMatrix().canonicalEulerAngles(2, 1, 0).reverse();
        values["tFusion"] = std::to_string(preview.m_tFusion);
        values["quaternion"] = {orientation.w(), orientation.x(), orientation.y(), orientation.z()};
        values["rpy"] = {rpy.x(), rpy.y(), rpy.z()};
        values["orientationValid"] = available && m_haveIMULeveling && preview.m_orientationValid;
        return values;
    }

    void w_Airy::resetIMUPreview()
    {
        if (!m_bIMUPreview)
        {
            return;
        }
        m_imuPreview.reset();
        m_imuLeveling.setIdentity();
        m_previewStamp = 0;
        m_haveIMULeveling = false;
    }

    void w_Airy::resetSensor(bool bClearOutput)
    {
        m_haveSequence = false;
        m_havePacket = false;
        m_lastMSOP = m_lastDIFOP = m_lastIMU = m_lastIMUStamp = 0;
        m_selectedIP.clear();
        m_observed = json::object();
        m_calibration = airy::Calibration{};
        m_latestIMU = airy::Imu{};
        resetIMUPreview();
        m_timedOut = false;
        if (bClearOutput && m_pIMUout)
        {
            m_pIMUout->clear();
        }
    }
}
