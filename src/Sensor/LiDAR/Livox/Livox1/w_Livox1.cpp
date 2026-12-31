// SDK-free Livox legacy Ethernet driver for Avia and standalone first-generation LiDARs.
#include "w_Livox1.h"
#include "../../../../Instance/JsonOrder.h"
#include "../../../../Protocol/w_JSONBase.h"

#include <initializer_list>
#include <poll.h>
#include <utility>

namespace kai
{
    namespace
    {
        json choices(std::initializer_list<std::pair<int, const char *>> values)
        {
            json result = json::array();
            for (const auto &value : values)
            {
                result.push_back({{"value", value.first}, {"label", value.second}});
            }
            return result;
        }

        template <size_t capacity>
        bool fail(std::array<int, capacity> &opened)
        {
            for (const int fd : opened)
            {
                if (fd >= 0)
                {
                    close(fd);
                }
            }
            return false;
        }

        string ipString(uint32_t address)
        {
            const auto *pData = reinterpret_cast<const uint8_t *>(&address);
            return std::to_string(pData[0]) + "." + std::to_string(pData[1]) + "." +
                   std::to_string(pData[2]) +
                   "." + std::to_string(pData[3]);
        }

        bool readIP(const json &value, uint32_t &address)
        {
            return value.is_string() &&
                   inet_pton(AF_INET, value.get<string>().c_str(), &address) == 1;
        }
    }

    static uint8_t minimumMajor(const uint8_t &type)
    {
        if (type == livox1::Mid40)
        {
            return 3;
        }
        if (type == livox1::Horizon)
        {
            return 6;
        }
        if (type == livox1::Tele15)
        {
            return 7;
        }
        return type == livox1::Mid70 ? 10 : 11;
    }

    static uint8_t minimumMinor(const uint8_t &type, const string &key)
    {
        if (type == livox1::Mid40)
        {
            return 7;
        }
        if (type == livox1::Horizon)
        {
            return 4;
        }
        if (type == livox1::Avia)
        {
            return 6;
        }
        return key == "lvxHighSensitivity" ? 9 : 3;
    }

    w_Livox1::w_Livox1() = default;

    w_Livox1::~w_Livox1()
    {
        stop();
    }

    bool w_Livox1::loadConfig()
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        IF_Le_F(m_started, "Stop Livox before loading its configuration");
        IF_F(!w_ModuleBase::loadConfig());
        if (!m_pJ->at("thread").contains("fps"))
        {
            m_pT->setTargetFPS(0);
        }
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
            LOG_E(JsonOrder::dumpErrors(errors, "w_Livox1"));
            return false;
        }
        IF_Le_F(!m_lvxIP, "Set lvxIP to the LiDAR IPv4 address");
        return true;
    }

    bool w_Livox1::saveConfig(bool bExport)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        IF_F(!w_ModuleBase::saveConfig(false));
        m_pJ->update(configValues());
        return !bExport || m_pJcfg->saveToFile();
    }

    bool w_Livox1::link(InstanceMgr *pM)
    {
        IF_F(!w_ModuleBase::link(pM));

        string tfName;
        jKv(*m_pJ, "w_TransformRigid", tfName);
        m_pTf =
            dynamic_cast<w_TransformRigid *>(static_cast<w_ModuleBase *>(pM->findModule(tfName)));
        IF_Le_F(!tfName.empty() && !m_pTf, "w_TransformRigid not found: " + tfName);
        m_mountOrientation = m_pTf ? m_pTf->getRotation() : Quaterniond::Identity();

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

    bool w_Livox1::check()
    {
        return m_pPCLout && m_pT && w_ModuleBase::check();
    }

    bool w_Livox1::start()
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        if (m_started)
        {
            return true;
        }
        if (!check())
        {
            return false;
        }
        m_state = State::Discovering;
        m_lastRx = m_lastHeartbeat = m_lastIMURx = 0;
        m_lvxDevType = livox1::Unknown;
        m_firmwareKnown = false;
        m_workState = 0;
        resetClocks();
        m_detectedSN.clear();
        m_observed = json::object();
        m_pending.clear();
        m_configFailed = false;
        if (m_bIMUPreview)
        {
            m_imuPreview.reset();
        }
        m_tIMU = 0;
        if (m_pIMUout)
        {
            m_pIMUout->clear();
        }
        m_lastError.clear();
        m_started = true;
        if (m_pT->startThread(getUpdate, this))
        {
            return true;
        }
        m_started = false;
        closeSockets();
        m_lastError = "Could not start Livox receive thread";
        return false;
    }

    void w_Livox1::stop()
    {
        // The worker owns the descriptors until it exits. Never join under its state lock.
        if (m_pT)
        {
            m_pT->stop();
            m_pT->join();
        }
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        closeSockets();
        m_started = false;
        m_state = State::Discovering;
        m_pending.clear();
        m_tLastPCL = 0;
        if (m_bIMUPreview)
        {
            m_imuPreview.reset();
        }
        m_tIMU = m_lastIMURx = 0;
    }

    void w_Livox1::clear()
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        m_tLastPCL = 0;
        if (m_pPCLout)
        {
            m_pPCLout->clear();
        }
    }

    void w_Livox1::console(void *console)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        w_ModuleBase::console(console);
        if (console)
        {
            static_cast<w_Console *>(console)->addMsg(
                "Livox1 state=" + std::to_string(static_cast<int>(m_state)) +
                " SN=" + m_detectedSN +
                " IMU=" + std::to_string(m_imuSamples) + " " + m_lastError);
        }
    }

    void w_Livox1::jsonCmd(const json &request, void *pJSONBase)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        auto *endpoint = static_cast<w_JSONBase *>(pJSONBase);
        if (!endpoint || !request.is_object() || !request.contains("cmd") ||
            !request.at("cmd").is_string())
        {
            return;
        }
        const string command = request.at("cmd");
        if (command != "getConfig" && command != "setConfig" && command != "saveConfig" &&
            command != "getIMU")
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
            }
            else
            {
                if (command == "setConfig")
                {
                    json errors;
                    reply["bSuccess"] = applyConfig(request.value("config", json()), true, errors);
                    reply["errors"] = errors;
                }
                else if (command == "saveConfig")
                {
                    reply["bSuccess"] = saveConfig(true);
                }
                size_t setting = 0;
                for (const auto &entry : m_pending)
                {
                    setting += entry.second.m_setting;
                }
                const bool open = m_state != State::Discovering && m_state != State::Handshaking;
                const char *state = "connected";
                if (m_state == State::Discovering)
                {
                    state = "discovering";
                }
                else if (m_state == State::Handshaking)
                {
                    state = "handshaking";
                }
                else if (m_state == State::Initializing)
                {
                    state = "initializing";
                }
                else if (m_state == State::Configuring)
                {
                    state = "configuring";
                }
                reply["config"] = configValues();
                reply["schema"] = controlSchema();
                reply["deviceOpen"] = open;
                reply["status"] = {
                    {"state", state},
                    {"serialNumber", m_detectedSN},
                    {"deviceType", m_lvxDevType},
                    {"commandPort", m_lvxCmdPort},
                    {"hostIP", ipString(m_hostIP)},
                    {"socketsOpen", m_started},
                    {"pointPackets", m_pointPackets},
                    {"points", m_points},
                    {"imuSamples", m_imuSamples},
                    {"invalidPackets", m_invalidPackets},
                    {"outOfOrderPackets", m_outOfOrderPackets},
                    {"commandErrors", m_commandErrors},
                    {"commandRetries", m_commandRetries},
                    {"pendingCommands", m_pending.size()},
                    {"pendingSettings", setting},
                    {"configApplied", m_state == State::Connected && !setting && !m_configFailed},
                    {"lastError", m_lastError},
                    {"observed", m_observed}};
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

    LVX1_CONFIG w_Livox1::getConfig()
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        return m_lvxCfg;
    }

    void w_Livox1::setConfig(const LVX1_CONFIG &config)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        const json patch = {{"lvxHostIP", ipString(config.m_hostIP)},
                            {"lvxHostPortPCL", config.m_hostPortPCL},
                            {"lvxHostPortIMU", config.m_hostPortIMU},
                            {"lvxCoordinate", config.m_coordinate},
                            {"lvxReturnMode", config.m_returnMode},
                            {"lvxScanPattern", config.m_scanPattern},
                            {"lvxWorkMode", config.m_workMode},
                            {"lvxIMUDataEn", config.m_imuDataEn},
                            {"lvxSampling", config.m_sampling},
                            {"lvxFan", config.m_fan},
                            {"lvxHighSensitivity", config.m_highSensitivity}};
        json errors;
        if (!applyConfig(patch, true, errors))
        {
            LOG_E(JsonOrder::dumpErrors(errors, "w_Livox1"));
        }
    }

    bool w_Livox1::openSockets(string &error)
    {
        error.clear();
        if (!m_lvxIP)
        {
            error = "Set lvxIP to the LiDAR IPv4 address";
            return false;
        }
        uint32_t hostIP = m_lvxCfg.m_hostIP;
        if (!hostIP)
        {
            // Use the route to the configured LiDAR to choose the handshake IP.
            const int probe = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
            if (probe < 0)
            {
                error = "Livox route socket: " + string(strerror(errno));
                return false;
            }
            sockaddr_in address{};
            address.sin_family = AF_INET;
            address.sin_addr.s_addr = m_lvxIP;
            address.sin_port = htons(m_lvxCmdPort);
            if (connect(probe, reinterpret_cast<sockaddr *>(&address), sizeof(address)) < 0)
            {
                error = "Livox route: " + string(strerror(errno));
                close(probe);
                return false;
            }
            socklen_t size = sizeof(address);
            if (getsockname(probe, reinterpret_cast<sockaddr *>(&address), &size) < 0 ||
                !address.sin_addr.s_addr)
            {
                error = "Cannot determine Livox host IP";
                close(probe);
                return false;
            }
            hostIP = address.sin_addr.s_addr;
            close(probe);
        }
        std::array<int, SocketCount> opened{{-1, -1, -1, -1}};
        const uint16_t ports[] = {m_broadcastPort, m_hostPortCmd, m_lvxCfg.m_hostPortPCL,
                                  m_lvxCfg.m_hostPortIMU};
        // Reserve the unicast ports before the shared discovery listener.
        for (size_t order = 1; order <= opened.size(); ++order)
        {
            const size_t iSocket = order % opened.size();
            const int fd = opened[iSocket] =
                socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
            if (fd < 0)
            {
                error = "Livox UDP socket: " + string(strerror(errno));
                return fail(opened);
            }
            if (setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &m_receiveBufferBytes,
                           sizeof(m_receiveBufferBytes)) < 0)
            {
                error = "Livox UDP receive buffer: " + string(strerror(errno));
                return fail(opened);
            }
            sockaddr_in address{};
            address.sin_family = AF_INET;
            // Legacy devices announce themselves by broadcast on UDP 55000.
            address.sin_addr.s_addr = iSocket == Broadcast ? INADDR_ANY : hostIP;
            address.sin_port = htons(ports[iSocket]);
            if (iSocket == Broadcast)
            {
                // Broadcast discovery can be shared by multiple Livox instances;
                // each instance filters by its configured LiDAR address and serial.
                constexpr int kReuseAddress = 1;
                if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &kReuseAddress,
                               sizeof(kReuseAddress)) < 0)
                {
                    error = "Livox discovery socket: " + string(strerror(errno));
                    return fail(opened);
                }
            }
            // Unicast channels bind exclusively to expose conflicting instances.
            if (bind(fd, reinterpret_cast<sockaddr *>(&address), sizeof(address)) < 0)
            {
                error = "Livox bind " + ipString(address.sin_addr.s_addr) + ":" +
                        std::to_string(ports[iSocket]) + ": " + strerror(errno);
                return fail(opened);
            }
        }
        closeSockets();
        m_sockets = opened;
        m_hostIP = hostIP;
        return true;
    }

    void w_Livox1::closeSockets()
    {
        for (int &fd : m_sockets)
        {
            if (fd >= 0)
            {
                close(fd);
            }
            fd = -1;
        }
        m_hostIP = 0;
    }

    bool w_Livox1::sendDatagram(const vector<uint8_t> &bytes)
    {
        if (m_sockets[Command] < 0 || bytes.empty())
        {
            return false;
        }
        sockaddr_in remote{};
        remote.sin_family = AF_INET;
        remote.sin_addr.s_addr = m_lvxIP;
        remote.sin_port = htons(m_lvxCmdPort);
        ssize_t sent;
        do
        {
            sent = sendto(m_sockets[Command], bytes.data(), bytes.size(), 0,
                          reinterpret_cast<sockaddr *>(&remote), sizeof(remote));
        } while (sent < 0 && errno == EINTR);
        if (sent == static_cast<ssize_t>(bytes.size()))
        {
            return true;
        }
        ++m_commandErrors;
        m_lastError =
            "Livox1 UDP send: " + string(sent < 0 ? strerror(errno) : "incomplete datagram");
        return false;
    }

    void w_Livox1::update()
    {
        while (m_pT->bRun())
        {
            m_pT->autoFPS();
            if (!m_pT->bRun())
            {
                break;
            }
            pollfd sockets[SocketCount]{};
            {
                std::unique_lock<std::recursive_mutex> lock(m_mutex);
                if (m_sockets[Command] < 0)
                {
                    const string previousError = m_lastError;
                    if (!openSockets(m_lastError))
                    {
                        if (m_lastError != previousError)
                        {
                            LOG_E(m_lastError);
                        }
                        // Retry without holding state locked; stop() wakes this wait.
                        lock.unlock();
                        m_pT->sleepT(kNsPerSec);
                        continue;
                    }
                }
                service(getTns());
                for (size_t i = 0; i < m_sockets.size(); ++i)
                {
                    sockets[i] = {m_sockets[i], POLLIN, 0};
                }
            }
            const int ready = poll(sockets, SocketCount, 20);
            if (!m_pT->bRun())
            {
                break;
            }
            if (ready < 0)
            {
                if (errno != EINTR)
                {
                    std::lock_guard<std::recursive_mutex> lock(m_mutex);
                    m_lastError = "Livox1 UDP poll: " + string(strerror(errno));
                }
                continue;
            }
            // A timeout already paced the loop; receive() skips sleep when data arrives.
            if (ready == 0)
            {
                m_pT->skipSleep();
            }
            for (size_t i = 0; i < m_sockets.size(); ++i)
            {
                std::lock_guard<std::recursive_mutex> lock(m_mutex);
                if (sockets[i].revents & (POLLIN | POLLERR))
                {
                    receive(i);
                }
                if (sockets[i].revents & (POLLHUP | POLLNVAL))
                {
                    m_lastError = "Livox1 UDP socket closed unexpectedly";
                }
            }
        }
    }

    void w_Livox1::receive(size_t channel)
    {
        for (unsigned batch = 0; batch < 256; ++batch)
        {
            uint8_t bytes[livox1::kMaxPacketSize];
            sockaddr_in source{};
            socklen_t size = sizeof(source);
            const ssize_t length = recvfrom(m_sockets[channel], bytes, sizeof(bytes), MSG_TRUNC,
                                            reinterpret_cast<sockaddr *>(&source), &size);
            if (length < 0)
            {
                if (errno == EINTR)
                {
                    continue;
                }
                if (errno != EAGAIN && errno != EWOULDBLOCK)
                {
                    m_lastError = "Livox1 UDP receive: " + string(strerror(errno));
                }
                break;
            }
            m_pT->skipSleep();
            if (source.sin_addr.s_addr != m_lvxIP)
            {
                continue;
            }
            if (length > static_cast<ssize_t>(sizeof(bytes)))
            {
                ++m_invalidPackets;
                continue;
            }
            if (channel == Broadcast || channel == Command)
            {
                if (ntohs(source.sin_port) != m_lvxCmdPort ||
                    !recvLivoxCmd(bytes, static_cast<size_t>(length)))
                {
                    continue;
                }
                if (bytes[9] == 0 && bytes[10] == livox1::Broadcast)
                {
                    handleBroadcast(bytes, static_cast<size_t>(length));
                }
                else if (channel == Command)
                {
                    handleCtrlCmdAck(bytes, static_cast<size_t>(length));
                }
            }
            else
            {
                if (m_state == State::Discovering || m_state == State::Handshaking)
                {
                    continue;
                }
                if (!recvLivoxData(bytes, static_cast<size_t>(length)))
                {
                    continue;
                }
                if ((bytes[9] == 6) != (channel == Imu) ||
                    !livox1::supportsData(m_lvxDevType, bytes[9]))
                {
                    ++m_invalidPackets;
                    continue;
                }
                if (channel == PointCloud)
                {
                    handlePointCloudData(bytes, static_cast<size_t>(length));
                }
                else
                {
                    handleIMUData(bytes, static_cast<size_t>(length));
                }
            }
        }
    }

    void w_Livox1::service(uint64_t now)
    {
        if (m_state != State::Discovering && m_lastRx && now - m_lastRx > m_timeoutNs)
        {
            reconnect("LiDAR timed out; waiting for its broadcast");
            return;
        }
        if (m_state == State::Discovering)
        {
            return;
        }
        for (auto it = m_pending.begin(); it != m_pending.end();)
        {
            auto &pending = it->second;
            const uint64_t interval = pending.m_switching ? m_timeoutNs : 500 * kNsPerMs;
            if (now - pending.m_sent < interval)
            {
                ++it;
                continue;
            }
            const uint8_t set = pending.m_bytes[9];
            const uint8_t id = pending.m_bytes[10];
            if (pending.m_attempts >= 3 || pending.m_switching)
            {
                ++m_commandErrors;
                const string error = "Livox1 command " + std::to_string(set) + ":" +
                                     std::to_string(id) + " timed out";
                if (set == 0 && (id == livox1::Handshake || id == livox1::DeviceInfo ||
                                 id == livox1::Heartbeat))
                {
                    reconnect(error + "; waiting for its broadcast");
                    return;
                }
                if (pending.m_setting)
                {
                    m_configFailed = true;
                }
                m_lastError = error;
                it = m_pending.erase(it);
                continue;
            }
            ++pending.m_attempts;
            ++m_commandRetries;
            pending.m_sent = now;
            if (set == 0 && id == livox1::Handshake)
            {
                // Released SDKs use ACK for the handshake request, whereas the
                // written protocol specifies CMD. Retry the documented form.
                vector<uint8_t> payload(pending.m_bytes.begin() + 11, pending.m_bytes.end() - 4);
                pending.m_bytes = livox1::makeCommand(set, id, livox1::Request, it->first, payload);
            }
            sendDatagram(pending.m_bytes);
            ++it;
        }
        if (m_state != State::Handshaking &&
            (!m_lastHeartbeat || now - m_lastHeartbeat >= kNsPerSec))
        {
            bool waiting = false;
            for (const auto &entry : m_pending)
            {
                waiting |=
                    entry.second.m_bytes[9] == 0 && entry.second.m_bytes[10] == livox1::Heartbeat;
            }
            if (!waiting)
            {
                sendCommand(0, livox1::Heartbeat);
            }
            m_lastHeartbeat = now;
        }
    }

    void w_Livox1::reconnect(const string &reason)
    {
        m_state = State::Discovering;
        m_pending.clear();
        m_firmwareKnown = false;
        m_configFailed = false;
        m_samplingSent = false;
        m_lastRx = m_lastHeartbeat = 0;
        m_workState = 0;
        m_lastError = reason;
        if (m_pPCLout)
        {
            m_pPCLout->clear();
        }
        resetClocks();
        if (m_pIMUout)
        {
            m_pIMUout->clear();
        }
    }

    bool w_Livox1::recvLivoxCmd(const uint8_t *bytes, size_t length)
    {
        if (livox1::validCommand(bytes, length))
        {
            return true;
        }
        ++m_invalidPackets;
        return false;
    }

    bool w_Livox1::recvLivoxData(const uint8_t *bytes, size_t length)
    {
        if (livox1::validData(bytes, length))
        {
            return true;
        }
        ++m_invalidPackets;
        return false;
    }

    void w_Livox1::handleBroadcast(const uint8_t *bytes, size_t length)
    {
        if (!livox1::validCommand(bytes, length) || bytes[4] != livox1::Message || bytes[9] != 0 ||
            bytes[10] != livox1::Broadcast || length != 34)
        {
            ++m_invalidPackets;
            return;
        }
        const uint8_t *payload = bytes + 11;
        const string serial(reinterpret_cast<const char *>(payload),
                            strnlen(reinterpret_cast<const char *>(payload), 16));
        if (!m_lvxSN.empty() && serial != m_lvxSN)
        {
            return;
        }
        if (!livox1::supportedDevice(payload[16]))
        {
            m_lastError =
                "Unsupported legacy device (standalone Mid-40, Mid-70, Tele-15, Horizon or Avia required)";
            return;
        }
        if (m_state == State::Handshaking)
        {
            return;
        }
        if (m_state != State::Discovering)
        {
            reconnect("LiDAR restarted; reconnecting");
        }
        m_detectedSN = serial;
        m_lvxDevType = payload[16];
        m_observed = json::object();
        m_lastError.clear();
        sendHandshake();
    }

    void w_Livox1::handleCtrlCmdAck(const uint8_t *bytes, size_t length)
    {
        if (!livox1::validCommand(bytes, length))
        {
            ++m_invalidPackets;
            return;
        }
        const uint8_t set = bytes[9];
        const uint8_t id = bytes[10];
        const uint8_t *payload = bytes + 11;
        const size_t payloadSize = length - livox1::kCommandOverhead;
        if (bytes[4] == livox1::Message && set == 0 && id == livox1::Abnormal)
        {
            if (payloadSize != 4)
            {
                ++m_invalidPackets;
                return;
            }
            m_observed["statusCode"] = livox1::u32(payload);
            return;
        }
        if (bytes[4] != livox1::Ack || !payloadSize)
        {
            return;
        }
        auto found = m_pending.find(livox1::u16(bytes + 5));
        if (found == m_pending.end() || found->second.m_bytes[9] != set ||
            found->second.m_bytes[10] != id)
        {
            return;
        }
        size_t expected = 1;
        if (set == 0 && id == livox1::DeviceInfo)
        {
            expected = 5;
        }
        else if (set == 0 && id == livox1::Heartbeat)
        {
            expected = 7;
        }
        else if (set == 0 && id == livox1::WriteParameter)
        {
            expected = 4;
        }
        else if (set == 0 && id == livox1::ReadParameter)
        {
            expected = payload[0] ? 4 : 9;
        }
        else if (set == 1 &&
                 (id == livox1::GetFan || id == livox1::GetReturn || id == livox1::GetImu))
        {
            expected = 2;
        }
        if (payloadSize != expected)
        {
            ++m_invalidPackets;
            return;
        }
        if (set == 0 && id == livox1::Heartbeat && !payload[0] && payload[1] > 4)
        {
            ++m_invalidPackets;
            return;
        }
        if (set == 0 && id == livox1::ReadParameter && !payload[0] &&
            (livox1::u16(payload + 4) != (found->second.m_key == "lvxHighSensitivity" ? 1 : 2) ||
             livox1::u16(payload + 6) != 1 || payload[8] > 1))
        {
            ++m_invalidPackets;
            return;
        }
        m_lastRx = getTns();
        if (set == 1 && id == livox1::WorkMode && payload[0] == 2)
        {
            found->second.m_switching = true;
            found->second.m_sent = m_lastRx;
            return;
        }
        const PendingCommand pending = found->second;
        m_pending.erase(found);
        if (payload[0] ||
            (set == 0 && (id == livox1::WriteParameter || id == livox1::ReadParameter) &&
             payload[3]))
        {
            ++m_commandErrors;
            if (pending.m_setting)
            {
                m_configFailed = true;
            }
            m_lastError = "LiDAR rejected command " + std::to_string(set) + ":" +
                          std::to_string(id) +
                " (" + pending.m_key + "), code " +
                          std::to_string(payload[0]);
            if (set == 0 &&
                (id == livox1::Handshake || id == livox1::DeviceInfo || id == livox1::Heartbeat))
            {
                reconnect(m_lastError);
            }
            return;
        }
        if (set == 0 && id == livox1::Handshake)
        {
            m_state = State::Initializing;
            sendCommand(0, livox1::DeviceInfo);
            sendCommand(0, livox1::Heartbeat);
            m_lastHeartbeat = getTns();
            return;
        }
        if (set == 0 && id == livox1::DeviceInfo)
        {
            memcpy(m_firmware.data(), payload + 1, 4);
            m_firmwareKnown = true;
            m_observed["firmware"] = vector<uint8_t>(m_firmware.begin(), m_firmware.end());
        }
        else if (set == 0 && id == livox1::Heartbeat)
        {
            m_workState = payload[1];
            m_observed["workState"] = m_workState;
            m_observed["feature"] = payload[2];
            m_observed["statusCode"] = livox1::u32(payload + 3);
            for (auto it = m_pending.begin(); it != m_pending.end();)
            {
                if (it->second.m_switching && m_workState == m_lvxCfg.m_workMode)
                {
                    m_observed["lvxWorkMode"] = m_workState;
                    it = m_pending.erase(it);
                }
                else
                {
                    ++it;
                }
            }
        }
        else if (!pending.m_key.empty())
        {
            const bool query = (set == 1 && (id == livox1::GetFan || id == livox1::GetReturn ||
                                             id == livox1::GetImu)) ||
                               (set == 0 && id == livox1::ReadParameter);
            const json desired = configValues().at(pending.m_key);
            if (query)
            {
                const uint8_t value = set == 0 ? payload[8] : payload[1];
                uint8_t maxValue = 1;
                if (pending.m_key == "lvxReturnMode")
                {
                    maxValue = m_lvxDevType == livox1::Avia ? 3 : 2;
                }
                if (value > maxValue)
                {
                    ++m_invalidPackets;
                    m_configFailed = true;
                    m_lastError = "Invalid setting readback from LiDAR";
                    return;
                }
                m_observed[pending.m_key] =
                    desired.is_boolean() ? json(static_cast<bool>(value)) : json(value);
                if (m_observed.at(pending.m_key) != desired)
                {
                    setLvxValue(pending.m_key);
                }
            }
            else
            {
                m_observed[pending.m_key] = desired;
            }
        }
        if (m_state == State::Initializing && m_firmwareKnown && m_workState > 0 && m_workState < 4)
        {
            configureDevice();
        }
        else
        {
            finishConfiguration();
        }
    }

    void w_Livox1::sendCommand(uint8_t set, uint8_t id, const vector<uint8_t> &payload,
                               bool setting, const string &key)
    {
        if (m_sockets[Command] < 0)
        {
            return;
        }
        // Sequence rollover must not replace an outstanding request.
        do
        {
            ++m_sequence;
        } while (m_pending.count(m_sequence));
        const uint8_t type = set == 0 && id == livox1::Handshake ? livox1::Ack : livox1::Request;
        PendingCommand pending;
        pending.m_bytes = livox1::makeCommand(set, id, type, m_sequence, payload);
        pending.m_sent = getTns();
        pending.m_setting = setting;
        pending.m_key = key;
        m_pending.emplace(m_sequence, pending);
        sendDatagram(pending.m_bytes);
    }

    void w_Livox1::sendHandshake()
    {
        vector<uint8_t> payload(livox1::hasImu(m_lvxDevType) ? 10 : 8);
        memcpy(payload.data(), &m_hostIP, 4);
        livox1::put16(payload.data() + 4, m_lvxCfg.m_hostPortPCL);
        livox1::put16(payload.data() + 6, m_hostPortCmd);
        if (payload.size() == 10)
        {
            livox1::put16(payload.data() + 8, m_lvxCfg.m_hostPortIMU);
        }
        m_state = State::Handshaking;
        m_lastRx = getTns();
        sendCommand(0, livox1::Handshake, payload);
    }

    void w_Livox1::configureDevice()
    {
        m_state = State::Configuring;
        m_configFailed = false;
        m_samplingSent = false;
        if ((m_lvxCfg.m_returnMode == 3 && m_lvxDevType != livox1::Avia) ||
            (m_lvxCfg.m_scanPattern && m_lvxDevType != livox1::Avia) ||
            (m_lvxCfg.m_returnMode && !supportsSetting("lvxReturnMode")) ||
            (m_lvxCfg.m_scanPattern && !supportsSetting("lvxScanPattern")))
        {
            m_configFailed = true;
            m_lastError = "Requested return mode or scan pattern is unsupported by this model";
            return;
        }
        setLvxValue("lvxCoordinate");
        if (m_workState != m_lvxCfg.m_workMode)
        {
            setLvxValue("lvxWorkMode");
        }
        // These settings persist in the device's flash. Read before writing so
        // restarts and browser reconnects do not cause unnecessary flash writes.
        for (const char *key :
             {"lvxReturnMode", "lvxIMUDataEn", "lvxFan", "lvxScanPattern", "lvxHighSensitivity"})
        {
            querySetting(key);
        }
        finishConfiguration();
    }

    void w_Livox1::finishConfiguration()
    {
        if (m_state != State::Configuring || m_configFailed)
        {
            return;
        }
        for (const auto &entry : m_pending)
        {
            if (entry.second.m_setting)
            {
                return;
            }
        }
        if (!m_samplingSent)
        {
            m_samplingSent = true;
            // Sampling is sent after work-mode completion and all format ACKs.
            // In power-saving/standby retain the desired sampling preference.
            if (m_lvxCfg.m_workMode == 1 || !m_lvxCfg.m_sampling)
            {
                setLvxValue("lvxSampling");
                return;
            }
        }
        m_state = State::Connected;
        m_lastError.clear();
    }

    void w_Livox1::setLvxValue(const string &key)
    {
        if (!supportsSetting(key))
        {
            return;
        }
        if (key == "lvxCoordinate")
        {
            sendCommand(0, livox1::Coordinate, {m_lvxCfg.m_coordinate}, true, key);
        }
        else if (key == "lvxSampling")
        {
            sendCommand(0, livox1::Sampling, {static_cast<uint8_t>(m_lvxCfg.m_sampling)}, true,
                        key);
        }
        else if (key == "lvxReturnMode")
        {
            sendCommand(1, livox1::SetReturn, {m_lvxCfg.m_returnMode}, true, key);
        }
        else if (key == "lvxIMUDataEn")
        {
            sendCommand(1, livox1::SetImu, {m_lvxCfg.m_imuDataEn}, true, key);
        }
        else if (key == "lvxFan")
        {
            sendCommand(1, livox1::SetFan, {static_cast<uint8_t>(m_lvxCfg.m_fan)}, true, key);
        }
        else if (key == "lvxWorkMode")
        {
            sendCommand(1, livox1::WorkMode, {m_lvxCfg.m_workMode}, true, key);
        }
        else if (key == "lvxScanPattern")
        {
            sendCommand(0, livox1::WriteParameter, {2, 0, 1, 0, m_lvxCfg.m_scanPattern}, true, key);
        }
        else if (key == "lvxHighSensitivity")
        {
            sendCommand(0, livox1::WriteParameter,
                        {1, 0, 1, 0, static_cast<uint8_t>(m_lvxCfg.m_highSensitivity)}, true, key);
        }
    }

    void w_Livox1::querySetting(const string &key)
    {
        if (!supportsSetting(key))
        {
            return;
        }
        if (key == "lvxReturnMode")
        {
            sendCommand(1, livox1::GetReturn, {}, true, key);
        }
        else if (key == "lvxIMUDataEn")
        {
            sendCommand(1, livox1::GetImu, {}, true, key);
        }
        else if (key == "lvxFan")
        {
            sendCommand(1, livox1::GetFan, {}, true, key);
        }
        else if (key == "lvxScanPattern")
        {
            sendCommand(0, livox1::ReadParameter, {1, 2, 0}, true, key);
        }
        else if (key == "lvxHighSensitivity")
        {
            sendCommand(0, livox1::ReadParameter, {1, 1, 0}, true, key);
        }
    }

    bool w_Livox1::supportsSetting(const string &key) const
    {
        if (m_lvxDevType == livox1::Unknown)
        {
            return true;
        }
        if (key == "lvxScanPattern" && m_lvxDevType != livox1::Avia)
        {
            return false;
        }
        if (key == "lvxIMUDataEn" && !livox1::hasImu(m_lvxDevType))
        {
            return false;
        }
        if (key == "lvxFan" && !livox1::hasFan(m_lvxDevType))
        {
            return false;
        }
        if (key == "lvxReturnMode" && m_lvxDevType == livox1::Mid40)
        {
            return false;
        }
        if (key == "lvxHighSensitivity" && m_lvxDevType != livox1::Tele15 &&
            m_lvxDevType != livox1::Avia)
        {
            return false;
        }
        if (key == "lvxFan" || key == "lvxReturnMode" || key == "lvxIMUDataEn" ||
            key == "lvxScanPattern" || key == "lvxHighSensitivity")
        {
            const uint8_t minMajor = minimumMajor(m_lvxDevType);
            const uint8_t minMinor = minimumMinor(m_lvxDevType, key);
            return !m_firmwareKnown || m_firmware[0] > minMajor ||
                   (m_firmware[0] == minMajor && m_firmware[1] >= minMinor);
        }
        return true;
    }

    void w_Livox1::handlePointCloudData(const uint8_t *bytes, size_t length)
    {
        if (!m_pPCLout || !livox1::validData(bytes, length) || bytes[9] == 6)
        {
            return;
        }
        const uint64_t stamp = dataTimestamp(bytes);
        if (bytes[8] == 4 && !stamp)
        {
            ++m_invalidPackets;
            return;
        } // unrepresentable PPS clock conversion
        m_lastRx = getTns();
        ++m_pointPackets;
        m_observed["timestampType"] = bytes[8];
        m_observed["pointDataType"] = bytes[9];
        m_observed["statusCode"] = livox1::u32(bytes + 4);
        if (m_tLastPCL && stamp <= m_tLastPCL)
        {
            ++m_outOfOrderPackets;
        }
        m_tLastPCL = stamp;
        const uint8_t type = bytes[9];
        const size_t stride = livox1::pointSize(type);
        const size_t echoes = livox1::returns(type);
        const Isometry3f pose = m_pTf ? m_pTf->getPoseCombinedf() : Isometry3f::Identity();
        vector<GEOMETRY_POINT> points;
        points.reserve(livox1::pointCount(type) * echoes);
        for (size_t pointIdx = 0; pointIdx < livox1::pointCount(type); ++pointIdx)
        {
            for (size_t echo = 0; echo < echoes; ++echo)
            {
                livox1::Point raw;
                if (!livox1::decodePoint(bytes + 18 + pointIdx * stride, type, echo, raw))
                {
                    continue;
                }
                const Vector3f position(raw.m_x, raw.m_y, raw.m_z);
                const float distance2 = position.squaredNorm();
                if (!position.allFinite() || distance2 <= 0 ||
                    distance2 < m_vRangeD.x() * m_vRangeD.x() ||
                    distance2 > m_vRangeD.y() * m_vRangeD.y())
                {
                    continue;
                }
                GEOMETRY_POINT point;
                point.m_vP = pose * position;
                point.m_vC = m_bReflectivity ? Vector3f::Constant(raw.m_reflectivity / 255.0f)
                                             : m_vColorDefault;
                point.m_tStamp =
                    livox1::pointTime(stamp, m_lvxDevType, type, pointIdx * echoes + echo);
                points.push_back(point);
                ++m_points;
            }
        }
        m_pPCLout->add(points);
    }

    void w_Livox1::handleIMUData(const uint8_t *bytes, size_t length)
    {
        if (!m_lvxCfg.m_imuDataEn || !livox1::validData(bytes, length) || bytes[9] != 6)
        {
            return;
        }
        const uint8_t *payload = bytes + 18;
        const Vector3f gyro(livox1::f32(payload), livox1::f32(payload + 4),
                            livox1::f32(payload + 8));
        const Vector3f acc = Vector3f(livox1::f32(payload + 12), livox1::f32(payload + 16),
                                      livox1::f32(payload + 20)) *
                             9.80665f;
        if (!acc.allFinite() || !gyro.allFinite())
        {
            ++m_invalidPackets;
            return;
        }
        const uint64_t stamp = dataTimestamp(bytes);
        if (!stamp)
        {
            ++m_invalidPackets;
            return;
        }
        if (m_tIMU && stamp <= m_tIMU)
        {
            ++m_outOfOrderPackets;
            if (m_tIMU - stamp < kNsPerSec)
            {
                return;
            }
            if (m_bIMUPreview)
            {
                m_imuPreview.reset();
            }
            if (m_pIMUout)
            {
                m_pIMUout->clear();
            }
        }
        m_tIMU = stamp;
        m_lastIMURx = getTns();
        m_lastRx = m_lastIMURx;
        ++m_imuSamples;
        if (m_pIMUout)
        {
            m_pIMUout->addAcc(acc, stamp);
            m_pIMUout->addGyro(gyro, stamp);
        }
        if (m_bIMUPreview)
        {
            m_imuPreview.addAcc(acc, stamp);
            m_imuPreview.addGyro(gyro, stamp);
            if (m_bIMUStab)
            {
                const auto preview = m_imuPreview.snapshot();
                if (preview.m_orientationValid && m_pTf)
                {
                    m_pTf->setAngles(preview.m_rpy.x(), preview.m_rpy.y(), 0.0);
                }
            }
        }
    }

    uint64_t w_Livox1::dataTimestamp(const uint8_t *bytes)
    {
        const uint8_t type = bytes[8];
        if (m_timeType != type)
        {
            resetClocks();
            m_timeType = type;
            if (m_pIMUout)
            {
                m_pIMUout->clear();
            }
        }
        uint64_t stamp = 0;
        if (!livox1::timestamp(bytes + 10, type, stamp))
        {
            return 0;
        }
        if (type != 4)
        {
            return stamp;
        }
        const uint64_t now = getTns();
        const int64_t offset = livox1::i64(bytes + 10);
        if (!m_ppsAnchorHost)
        {
            m_ppsAnchorHost = now;
            m_ppsAnchorOffset = offset;
        }
        // PPS carries no date or seconds counter and can be negative for IMU.
        // Reconstruct elapsed whole seconds against the monotonic receive clock,
        // using one anchor for BOTH streams; this also tolerates reordered packets
        // across a PPS edge and idle intervals longer than one second.
        // The offset is an untrusted signed 64-bit wire value. Subtract and
        // multiply in a wider floating representation to avoid signed overflow
        // even for malformed extreme offsets. Reject results outside our clock.
        const long double elapsed = static_cast<long double>(now - m_ppsAnchorHost);
        const long double seconds = std::round(
            (elapsed - (static_cast<long double>(offset) - m_ppsAnchorOffset)) / kNsPerSec);
        const long double mapped = kNsPerSec + seconds * kNsPerSec + offset;
        return mapped > 0 && mapped < static_cast<long double>(UINT64_MAX - 1000000ULL)
                   ? static_cast<uint64_t>(mapped)
                   : 0;
    }

    void w_Livox1::resetClocks()
    {
        m_tLastPCL = 0;
        m_timeType = 255;
        m_ppsAnchorHost = 0;
        m_ppsAnchorOffset = 0;
        m_tIMU = m_lastIMURx = 0;
        if (m_bIMUPreview)
        {
            m_imuPreview.reset();
        }
    }

    json w_Livox1::configValues() const
    {
        return {{"lvxSN", m_lvxSN},
                {"lvxIP", ipString(m_lvxIP)},
                {"lvxHostIP", ipString(m_lvxCfg.m_hostIP)},
                {"lvxPortBroadcast", m_broadcastPort},
                {"lvxPortCmd", m_lvxCmdPort},
                {"lvxHostPortCmd", m_hostPortCmd},
                {"lvxHostPortPCL", m_lvxCfg.m_hostPortPCL},
                {"lvxHostPortIMU", m_lvxCfg.m_hostPortIMU},
                {"receiveBufferBytes", m_receiveBufferBytes},
                {"lvxCoordinate", m_lvxCfg.m_coordinate},
                {"lvxReturnMode", m_lvxCfg.m_returnMode},
                {"lvxScanPattern", m_lvxCfg.m_scanPattern},
                {"lvxWorkMode", m_lvxCfg.m_workMode},
                {"lvxIMUDataEn", m_lvxCfg.m_imuDataEn},
                {"lvxSampling", m_lvxCfg.m_sampling},
                {"lvxFan", m_lvxCfg.m_fan},
                {"lvxHighSensitivity", m_lvxCfg.m_highSensitivity},
                {"bIMUPreview", m_bIMUPreview},
                {"bIMUStab", m_bIMUStab},
                {"bReflectivity", m_bReflectivity},
                {"tOutSec", m_timeoutNs / kNsPerSec},
                {"vColorDefault", {m_vColorDefault.x(), m_vColorDefault.y(), m_vColorDefault.z()}},
                {"vRangeD", {m_vRangeD.x(), m_vRangeD.y()}}};
    }

    json w_Livox1::controlSchema() const
    {
        json schema = json::object();
        schema["lvxCoordinate"] = {{"type", "integer"},
                                   {"label", "Coordinates"},
                                   {"choices", choices({{0, "Cartesian"}, {1, "Spherical"}})}};
        schema["lvxReturnMode"] = {
            {"type", "integer"},
            {"label", "Return mode"},
            {"choices",
             choices({{0, "First"}, {1, "Strongest"}, {2, "Dual"}, {3, "Triple (Avia)"}})}};
        if (m_lvxDevType != livox1::Unknown && m_lvxDevType != livox1::Avia)
        {
            schema["lvxReturnMode"]["choices"].erase(3);
        }
        schema["lvxScanPattern"] = {
            {"type", "integer"},
            {"label", "Scan pattern"},
            {"choices", choices({{0, "Non-repetitive"}, {1, "Repetitive (Avia)"}})}};
        schema["lvxWorkMode"] = {
            {"type", "integer"},
            {"label", "Work mode"},
            {"choices", choices({{1, "Normal"}, {2, "Power saving"}, {3, "Standby"}})}};
        schema["lvxIMUDataEn"] = {{"type", "integer"},
                                  {"label", "IMU output"},
                                  {"choices", choices({{0, "Disabled"}, {1, "200 Hz"}})}};
        schema["lvxSampling"] = {{"type", "bool"},
                                 {"label", "Stream point cloud"},
                                 {"description", "Starts sampling when work mode is Normal"}};
        schema["lvxFan"] = {
            {"type", "bool"},
            {"label", "Cooling fan"},
            {"description", "Supported by Mid-40, Horizon and Tele-15 firmware with fan control"}};
        schema["lvxHighSensitivity"] = {
            {"type", "bool"},
            {"label", "High sensitivity"},
            {"description", "High sensitivity detection on Avia and Tele-15"}};
        for (const char *key :
             {"lvxReturnMode", "lvxScanPattern", "lvxIMUDataEn", "lvxFan", "lvxHighSensitivity"})
        {
            schema[key]["supported"] = supportsSetting(key);
            if (!supportsSetting(key))
            {
                schema[key]["readOnly"] = true;
                schema[key]["description"] = "Unsupported by the detected model/firmware; ignored";
            }
        }
        schema["tOutSec"] = {
            {"type", "integer"}, {"label", "Disconnect timeout (s)"}, {"min", 2}, {"max", 120}};
        schema["bIMUPreview"] = {
            {"type", "bool"},
            {"label", "Enable IMU preview"},
            {"description",
             "Compute viewer orientation and graphs; raw d_IMUStream output is independent"}};
        schema["bIMUStab"] = {
            {"type", "bool"},
            {"label", "Stabilize cloud roll/pitch"},
            {"description",
             "Requires IMU preview. Disable for SLAM, which performs its own fusion"}};
        schema["bReflectivity"] = {{"type", "bool"}, {"label", "Reflectivity coloring"}};
        schema["vColorDefault"] = {{"type", "array"},
                                   {"label", "Default RGB color"},
                                   {"length", 3},
                                   {"min", 0},
                                   {"max", 1}};
        schema["vRangeD"] = {{"type", "range"},
                             {"label", "Distance range (m)"},
                             {"length", 2},
                             {"min", 0},
                             {"max", 10000}};
        for (const char *key : {"lvxSN", "lvxIP", "lvxHostIP"})
        {
            schema[key] = {{"type", "string"},
                           {"readOnly", true},
                           {"category", "Network"},
                           {"description", "Edit this Livox instance in JSON and restart"}};
        }
        schema["lvxSN"]["description"] = "Optional broadcast code filter (up to 15 characters)";
        schema["lvxHostIP"]["description"] =
            "Local IPv4 address; 0.0.0.0 selects the route to lvxIP";
        for (const char *key : {"lvxPortBroadcast", "lvxPortCmd", "lvxHostPortCmd",
                                "lvxHostPortPCL", "lvxHostPortIMU"})
        {
            schema[key] = {
                {"type", "integer"},
                {"min", 1},
                {"max", 65535},
                {"readOnly", true},
                {"category", "Network"},
                {"description", "UDP port; edit this Livox instance in JSON and restart"}};
        }
        schema["receiveBufferBytes"] = {
            {"type", "integer"},
            {"min", 65536},
            {"max", 67108864},
            {"readOnly", true},
            {"category", "Network"},
            {"description",
             "Requested kernel receive buffer per socket (bytes); restart to apply"}};
        return schema;
    }

    json w_Livox1::imuValues() const
    {
        IMUPreview::Snapshot sample;
        if (m_bIMUPreview)
        {
            sample = m_imuPreview.snapshot();
        }
        const uint64_t now = getTns();
        const bool open = m_state != State::Discovering && m_state != State::Handshaking;
        const bool enabled = m_lvxCfg.m_imuDataEn && supportsSetting("lvxIMUDataEn");
        const bool available = m_bIMUPreview && open && enabled && sample.m_tGyro && m_lastIMURx &&
                               now - m_lastIMURx < kNsPerSec / 2;
        return {{"enabled", enabled},
                {"previewEnabled", m_bIMUPreview},
                {"deviceOpen", open},
                {"available", available},
                {"tGyro", std::to_string(sample.m_tGyro)},
                {"tAcc", std::to_string(sample.m_tAcc)},
                {"tFusion", std::to_string(sample.m_tFusion)},
                {"gyro", {sample.m_gyro.x(), sample.m_gyro.y(), sample.m_gyro.z()}},
                {"acc", {sample.m_acc.x(), sample.m_acc.y(), sample.m_acc.z()}},
                {"quaternion",
                 {sample.m_quaternion.w(), sample.m_quaternion.x(), sample.m_quaternion.y(),
                  sample.m_quaternion.z()}},
                {"rpy", {sample.m_rpy.x(), sample.m_rpy.y(), sample.m_rpy.z()}},
                {"fusion", true},
                {"orientationValid", available && sample.m_orientationValid}};
    }

    bool w_Livox1::applyConfig(const json &patch, bool live, json &errors)
    {
        errors = json::object();
        if (!patch.is_object())
        {
            errors["config"] = "Expected an object";
            return false;
        }
        const json before = configValues();
        const json schema = controlSchema();
        json next = before;
        for (const auto &field : patch.items())
        {
            const string key = field.key();
            const json &value = field.value();
            if (!schema.contains(key))
            {
                errors[key] = "Unknown parameter";
                continue;
            }
            const json &spec = schema.at(key);
            if (live && spec.value("readOnly", false) && value != before.at(key))
            {
                errors[key] = spec.value("supported", true)
                                  ? "Edit the JSON configuration and restart"
                                  : "Unsupported by the detected model/firmware";
                continue;
            }
            bool valid = true;
            if (key == "lvxSN")
            {
                valid = value.is_string() && value.get<string>().size() <= 15;
            }
            else if (key == "lvxIP" || key == "lvxHostIP")
            {
                uint32_t address = 0;
                valid = readIP(value, address) && (key == "lvxHostIP" || address != 0) &&
                        (address == 0 || (ntohl(address) >> 24) > 0) &&
                        (ntohl(address) >> 24) < 224;
            }
            else if (spec.value("type", "") == "bool")
            {
                valid = value.is_boolean();
            }
            else if (spec.contains("choices"))
            {
                valid = false;
                if (value.is_number_integer())
                {
                    for (const auto &choice : spec["choices"])
                    {
                        valid |= value == choice["value"];
                    }
                }
            }
            else if (spec.value("type", "") == "array" || spec.value("type", "") == "range")
            {
                valid = value.is_array() && value.size() == spec.at("length").get<size_t>();
                if (valid)
                {
                    for (const auto &element : value)
                    {
                        valid &= element.is_number() && std::isfinite(element.get<double>()) &&
                                 element.get<double>() >= spec.at("min").get<double>() &&
                                 element.get<double>() <= spec.at("max").get<double>();
                    }
                }
                if (valid && key == "vRangeD")
                {
                    valid = value[0].get<double>() < value[1].get<double>();
                }
            }
            else
            {
                valid = value.is_number_integer() &&
                        value.get<double>() >= spec.value("min", 0.0) &&
                        value.get<double>() <= spec.value("max", 255.0);
            }
            if (!valid)
            {
                errors[key] = "Invalid value or outside supported range";
                continue;
            }
            next[key] = value;
        }
        const char *ports[] = {"lvxPortBroadcast", "lvxHostPortCmd", "lvxHostPortPCL",
                               "lvxHostPortIMU"};
        for (size_t i = 0; i < 4; ++i)
        {
            for (size_t j = 0; j < i; ++j)
            {
                if (next.at(ports[i]) == next.at(ports[j]))
                {
                    errors[ports[i]] = "Local UDP ports must be distinct";
                }
            }
        }
        if (next.at("bIMUStab").get<bool>() && !next.at("bIMUPreview").get<bool>())
        {
            errors["bIMUStab"] =
                "bIMUStab requires bIMUPreview=true; enable preview or disable stabilization";
        }
        if (!errors.empty())
        {
            return false;
        }
        m_lvxSN = next.at("lvxSN");
        readIP(next.at("lvxIP"), m_lvxIP);
        readIP(next.at("lvxHostIP"), m_lvxCfg.m_hostIP);
        m_broadcastPort = next.at("lvxPortBroadcast");
        m_lvxCmdPort = next.at("lvxPortCmd");
        m_hostPortCmd = next.at("lvxHostPortCmd");
        m_receiveBufferBytes = next.at("receiveBufferBytes");
        m_lvxCfg.m_hostPortPCL = next.at("lvxHostPortPCL");
        m_lvxCfg.m_hostPortIMU = next.at("lvxHostPortIMU");
        m_lvxCfg.m_coordinate = next.at("lvxCoordinate");
        m_lvxCfg.m_returnMode = next.at("lvxReturnMode");
        m_lvxCfg.m_scanPattern = next.at("lvxScanPattern");
        m_lvxCfg.m_workMode = next.at("lvxWorkMode");
        m_lvxCfg.m_imuDataEn = next.at("lvxIMUDataEn");
        m_lvxCfg.m_sampling = next.at("lvxSampling");
        m_lvxCfg.m_fan = next.at("lvxFan");
        m_lvxCfg.m_highSensitivity = next.at("lvxHighSensitivity");
        m_bIMUPreview = next.at("bIMUPreview");
        m_bIMUStab = next.at("bIMUStab");
        m_bReflectivity = next.at("bReflectivity");
        m_timeoutNs = next.at("tOutSec").get<uint64_t>() * kNsPerSec;
        for (int i = 0; i < 3; ++i)
        {
            m_vColorDefault[i] = next.at("vColorDefault")[i];
        }
        for (int i = 0; i < 2; ++i)
        {
            m_vRangeD[i] = next.at("vRangeD")[i];
        }
        if (before != next)
        {
            if (m_bIMUPreview && (before.at("bIMUPreview") != next.at("bIMUPreview") ||
                                  before.at("lvxIMUDataEn") != next.at("lvxIMUDataEn")))
            {
                m_imuPreview.reset();
            }
            if (before.at("lvxIMUDataEn") != next.at("lvxIMUDataEn"))
            {
                m_tIMU = 0;
                if (live && m_pIMUout)
                {
                    m_pIMUout->clear();
                }
            }
            if (live && !m_bIMUStab && before.at("bIMUStab") != next.at("bIMUStab"))
            {
                // Restore the configured mounting transform after preview stabilization.
                if (m_pTf)
                {
                    m_pTf->setRotation(m_mountOrientation, true);
                }
            }
        }
        if (live && m_state != State::Discovering && m_state != State::Handshaking &&
            m_state != State::Initializing)
        {
            bool changed = false;
            for (const char *key :
                 {"lvxCoordinate", "lvxReturnMode", "lvxScanPattern", "lvxWorkMode", "lvxIMUDataEn",
                  "lvxSampling", "lvxFan", "lvxHighSensitivity"})
            {
                changed |= before.at(key) != next.at(key);
            }
            if (changed || (m_configFailed && !patch.empty()))
            {
                // Cancel obsolete setting transactions before issuing a new
                // configuration. Old sequence numbers can no longer ACK newer
                // desired values or resend superseded payloads.
                for (auto it = m_pending.begin(); it != m_pending.end();)
                {
                    if (it->second.m_setting)
                    {
                        it = m_pending.erase(it);
                    }
                    else
                    {
                        ++it;
                    }
                }
                m_lastError.clear();
                configureDevice();
            }
        }
        return true;
    }
}
