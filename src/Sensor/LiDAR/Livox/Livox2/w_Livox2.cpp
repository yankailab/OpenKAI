// Livox SDK2 Ethernet driver. Mid-360 uses non-repetitive, timestamped scans.
#include "w_Livox2.h"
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

    static const char *connectionState(const LVX2_STATE &state)
    {
        if (state == lvxState_deviceQuery)
        {
            return "discovering";
        }
        return state == lvxState_init ? "configuring" : "connected";
    }

    w_Livox2::w_Livox2()
    {
        m_lvxCfg.init();
    }

    w_Livox2::~w_Livox2()
    {
        stop();
    }

    bool w_Livox2::loadConfig()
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
            LOG_E(JsonOrder::dumpErrors(errors, "w_Livox2"));
            return false;
        }
        IF_Le_F(!m_lvxIP, "Set lvxIP to the LiDAR IPv4 address");
        return true;
    }

    bool w_Livox2::saveConfig(bool bExport)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        IF_F(!w_ModuleBase::saveConfig(false));
        m_pJ->update(configValues());
        return !bExport || m_pJcfg->saveToFile();
    }

    bool w_Livox2::link(InstanceMgr *pM)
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

    bool w_Livox2::check()
    {
        return m_pPCLout && m_pT && w_ModuleBase::check();
    }

    bool w_Livox2::start()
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
        m_lvxState = lvxState_deviceQuery;
        m_lvxCmdPort = 0;
        m_lastRx = m_lastDiscovery = m_lastQuery = m_lastIMURx = 0;
        m_detectedSN.clear();
        m_observed = json::object();
        m_pending.clear();
        m_configFailed = false;
        m_tLastPCL = 0;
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

    void w_Livox2::stop()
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
        m_lvxState = lvxState_deviceQuery;
        m_pending.clear();
        m_tLastPCL = 0;
        if (m_bIMUPreview)
        {
            m_imuPreview.reset();
        }
        m_tIMU = m_lastIMURx = 0;
    }

    void w_Livox2::console(void *console)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        w_ModuleBase::console(console);
        if (console)
        {
            static_cast<w_Console *>(console)->addMsg(
                "Livox state=" + std::to_string(m_lvxState) + " SN=" + m_detectedSN +
                " IMU=" + std::to_string(m_imuSamples) + " " + m_lastError);
        }
    }

    void w_Livox2::jsonCmd(const json &request, void *pJSONBase)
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
                    setting += entry.second.m_command.m_cmdId == kLvx2CmdSet;
                }
                reply["config"] = configValues();
                reply["schema"] = controlSchema();
                reply["deviceOpen"] = m_lvxState != lvxState_deviceQuery;
                reply["status"] = {{"state", connectionState(m_lvxState)},
                    {"serialNumber", m_detectedSN}, {"deviceType", m_lvxDevType},
                    {"commandPort", m_lvxCmdPort}, {"hostIP", ipString(m_hostIP)},
                    {"socketsOpen", m_started},
                    {"pointPackets", m_pointPackets},
                    {"points", m_points},
                    {"imuSamples", m_imuSamples},
                    {"invalidPackets", m_invalidPackets},
                    {"outOfOrderPackets", m_outOfOrderPackets},
                    {"commandErrors", m_commandErrors},
                    {"commandRetries", m_commandRetries},
                    {"pendingCommands", m_pending.size()},
                    {"configApplied",
                        m_lvxState != lvxState_deviceQuery && !setting && !m_configFailed},
                    {"lastError", m_lastError}, {"observed", m_observed}};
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

    void w_Livox2::clear()
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        m_tLastPCL = 0;
        if (m_pPCLout)
        {
            m_pPCLout->clear();
        }
    }

    LVX2_CONFIG w_Livox2::getConfig()
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        return m_lvxCfg;
    }

    void w_Livox2::setConfig(const LVX2_CONFIG &cfg)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        json errors;
        const json patch = {
            {"lvxPCLDataType", cfg.m_pclDataType}, {"lvxPatternMode", cfg.m_patternMode},
            {"lvxDetectMode", cfg.m_detectMode}, {"lvxWorkMode", cfg.m_workMode},
            {"lvxIMUDataEn", cfg.m_imuDataEn},
            {"lvxHostIP", ipString(cfg.m_hostIP)},
            {"lvxHostPortState", cfg.m_hostPortState},
            {"lvxHostPortPCL", cfg.m_hostPortPCL},
            {"lvxHostPortIMU", cfg.m_hostPortIMU}};
        if (!applyConfig(patch, true, errors))
        {
            LOG_E(JsonOrder::dumpErrors(errors, "w_Livox2"));
        }
    }

    bool w_Livox2::openSockets(string &error)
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
            // Route lookup is separate from discovery: connecting the discovery
            // socket would discard the Mid-360's broadcast discovery replies.
            const int probe = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
            if (probe < 0)
            {
                error = "Livox route socket: " + string(strerror(errno));
                return false;
            }
            sockaddr_in address{};
            address.sin_family = AF_INET;
            address.sin_addr.s_addr = m_lvxIP;
            address.sin_port = htons(m_queryPort);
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
        std::array<int, SocketCount> opened{{-1, -1, -1, -1, -1}};
        const uint16_t ports[] = {0, m_hostPortCmd, m_lvxCfg.m_hostPortState,
                                  m_lvxCfg.m_hostPortPCL, m_lvxCfg.m_hostPortIMU};
        // Reserve fixed ports first so discovery's ephemeral port cannot occupy one.
        for (size_t order = 1; order <= opened.size(); ++order)
        {
            const size_t socketIdx = order % opened.size();
            const int fd = opened[socketIdx] =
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
            // Discovery replies are broadcast to the request's source port.
            // The other channels receive unicast on the selected local address.
            address.sin_addr.s_addr = socketIdx == Query ? INADDR_ANY : hostIP;
            address.sin_port = htons(ports[socketIdx]);
            // Exclusive binds make conflicting drivers fail visibly instead of stealing datagrams.
            if (bind(fd, reinterpret_cast<sockaddr *>(&address), sizeof(address)) < 0)
            {
                error = "Livox bind " + ipString(address.sin_addr.s_addr) + ":" +
                        std::to_string(ports[socketIdx]) + ": " + strerror(errno);
                return fail(opened);
            }
        }
        closeSockets();
        m_sockets = opened;
        m_hostIP = hostIP;
        return true;
    }

    void w_Livox2::closeSockets()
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

    bool w_Livox2::sendDatagram(SocketChannel channel, uint16_t port, const LIVOX2_CMD &cmd)
    {
        if (m_sockets[channel] < 0 || !port)
        {
            return false;
        }
        sockaddr_in remote{};
        remote.sin_family = AF_INET;
        remote.sin_addr.s_addr = m_lvxIP;
        remote.sin_port = htons(port);
        ssize_t sent;
        do
        {
            sent = sendto(m_sockets[channel], &cmd, cmd.m_length, 0,
                          reinterpret_cast<sockaddr *>(&remote), sizeof(remote));
        } while (sent < 0 && errno == EINTR);
        if (sent == cmd.m_length)
        {
            return true;
        }
        ++m_commandErrors;
        m_lastError =
            "Livox UDP send: " + string(sent < 0 ? strerror(errno) : "incomplete datagram");
        return false;
    }

    void w_Livox2::update()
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
                    m_lastError = "Livox UDP poll: " + string(strerror(errno));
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
                // Release between bounded channel batches so JSON commands and stop cannot starve.
                std::lock_guard<std::recursive_mutex> lock(m_mutex);
                if (sockets[i].revents & (POLLIN | POLLERR))
                {
                    receive(i);
                }
                if (sockets[i].revents & (POLLHUP | POLLNVAL))
                {
                    m_lastError = "Livox UDP socket closed unexpectedly";
                }
            }
        }
    }

    void w_Livox2::receive(size_t channel)
    {
        for (unsigned packetIdx = 0; packetIdx < 256; ++packetIdx)
        {
            uint8_t bytes[kLvx2BufferSize];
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
                    m_lastError = "Livox UDP receive: " + string(strerror(errno));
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
            if (channel != Query && m_lvxState == lvxState_deviceQuery)
            {
                continue;
            }
            if (channel == PointCloud || channel == Imu)
            {
                LIVOX2_DATA data;
                if (!recvLivoxData(bytes, static_cast<size_t>(length), &data))
                {
                    continue;
                }
                if ((data.m_dataType == kLivoxLidarImuData) != (channel == Imu))
                {
                    ++m_invalidPackets;
                    continue;
                }
                if (channel == PointCloud)
                {
                    handlePointCloudData(data);
                }
                else
                {
                    handleIMUData(data);
                }
            }
            else
            {
                LIVOX2_CMD cmd;
                if (!recvLivoxCmd(bytes, static_cast<size_t>(length), &cmd))
                {
                    continue;
                }
                if (channel == Query)
                {
                    handleDeviceQuery(cmd);
                }
                else if (channel == Command)
                {
                    handleCtrlCmdAck(cmd);
                }
                else
                {
                    handlePushCmd(cmd);
                }
            }
        }
    }

    void w_Livox2::service(uint64_t now)
    {
        if (m_lvxState != lvxState_deviceQuery && m_lastRx && now - m_lastRx > m_timeoutNs)
        {
            m_lvxState = lvxState_deviceQuery;
            m_lvxCmdPort = 0;
            m_lastDiscovery = 0;
            if (m_pPCLout)
            {
                m_pPCLout->clear();
            }
            m_pending.clear();
            m_configFailed = false;
            m_lastError = "LiDAR timed out; rediscovering";
            m_tLastPCL = 0;
            if (m_bIMUPreview)
            {
                m_imuPreview.reset();
            }
            m_tIMU = m_lastIMURx = 0;
            if (m_pIMUout)
            {
                m_pIMUout->clear();
            }
        }
        if (m_lvxState == lvxState_deviceQuery)
        {
            if (!m_lastDiscovery || now - m_lastDiscovery >= kNsPerSec)
            {
                sendDeviceQuery();
                m_lastDiscovery = now;
            }
            return;
        }
        for (auto it = m_pending.begin(); it != m_pending.end();)
        {
            auto &pending = it->second;
            if (now - pending.m_sent < 500 * kNsPerMs)
            {
                ++it;
                continue;
            }
            if (pending.m_attempts >= 3)
            {
                ++m_commandErrors;
                if (pending.m_command.m_cmdId == kLvx2CmdSet)
                {
                    m_configFailed = true;
                }
                m_lastError = "LiDAR command " + std::to_string(pending.m_command.m_cmdId) +
                              " timed out after 3 attempts";
                it = m_pending.erase(it);
                continue;
            }
            ++pending.m_attempts;
            ++m_commandRetries;
            pending.m_sent = now;
            sendDatagram(Command, m_lvxCmdPort, pending.m_command);
            ++it;
        }
        if (m_pending.empty() && now - m_lastQuery >= 2 * kNsPerSec)
        {
            getLvxConfig();
            m_lastQuery = now;
        }
    }

    bool w_Livox2::recvLivoxCmd(const uint8_t *bytes, size_t length, LIVOX2_CMD *cmd, bool parity)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        if (!cmd || !livox2::validCommand(bytes, length, parity))
        {
            ++m_invalidPackets;
            return false;
        }
        static_assert(offsetof(LIVOX2_CMD, m_data) == kLvx2CommandHeaderSize,
                      "Livox command layout");
        memset(cmd, 0, sizeof(*cmd));
        memcpy(cmd, bytes, length);
        return true;
    }

    bool w_Livox2::recvLivoxData(const uint8_t *bytes, size_t length, LIVOX2_DATA *data,
                                 bool parity)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        if (!data || !livox2::validData(bytes, length, parity))
        {
            ++m_invalidPackets;
            return false;
        }
        const uint8_t *pBytes = bytes;
        data->m_version = pBytes[0];
        data->m_length = livox2::u16(pBytes + 1);
        data->m_timeInterval = livox2::u16(pBytes + 3);
        data->m_dotNum = livox2::u16(pBytes + 5);
        data->m_udpCnt = livox2::u16(pBytes + 7);
        data->m_frameCnt = pBytes[9];
        data->m_dataType = pBytes[10];
        data->m_timeType = pBytes[11];
        memcpy(data->m_rsvd, pBytes + 12, 12);
        data->m_crc32 = livox2::u32(pBytes + 24);
        memcpy(data->m_timestamp, pBytes + 28, 8);
        memcpy(data->m_data, pBytes + 36, data->m_length - 36);
        return true;
    }

    void w_Livox2::sendDeviceQuery()
    {
        LIVOX2_CMD cmd;
        cmd.init(kLvx2CmdDiscover, kLvx2CmdReq, ++m_sequence);
        cmd.calcCRC();
        sendDatagram(Query, m_queryPort, cmd);
    }

    void w_Livox2::handleDeviceQuery(const LIVOX2_CMD &cmd)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        if (m_lvxState != lvxState_deviceQuery)
        {
            return;
        }
        if (cmd.m_cmdId != kLvx2CmdDiscover || cmd.m_cmdType != kLvx2CmdAck || cmd.m_length < 48 ||
            cmd.m_data[0])
        {
            return;
        }
        uint32_t address;
        memcpy(&address, cmd.m_data + 18, 4);
        if (address != m_lvxIP || !livox2::u16(cmd.m_data + 22))
        {
            return;
        }
        const string serial(reinterpret_cast<const char *>(cmd.m_data + 2),
                            strnlen(reinterpret_cast<const char *>(cmd.m_data + 2), 16));
        if (!m_lvxSN.empty() && serial != m_lvxSN)
        {
            return;
        }
        m_detectedSN = serial;
        m_lvxCmdPort = livox2::u16(cmd.m_data + 22);
        m_lvxDevType = cmd.m_data[1];
        m_lastRx = getTns();
        // The sensor advertises its command endpoint; do not assume a fixed model-specific port.
        m_lvxState = lvxState_init;
        m_pending.clear();
        m_configFailed = false;
        m_lastError.clear();
        m_tLastPCL = 0;
        if (m_bIMUPreview)
        {
            m_imuPreview.reset();
        }
        m_tIMU = 0;
        if (m_pIMUout)
        {
            m_pIMUout->clear();
        }
        configureDevice();
    }

    void w_Livox2::sendCommand(LIVOX2_CMD cmd)
    {
        if (m_sockets[Command] < 0 || !m_lvxCmdPort)
        {
            return;
        }
        cmd.m_seqNum = ++m_sequence;
        cmd.calcCRC();
        const uint64_t now = getTns();
        m_pending.emplace(cmd.m_seqNum, PendingCommand{cmd, now, 1});
        sendDatagram(Command, m_lvxCmdPort, cmd);
    }

    void w_Livox2::setLvxByte(uint16_t key, uint8_t value)
    {
        // A newer browser edit supersedes retries of an older value.
        for (auto it = m_pending.begin(); it != m_pending.end();)
        {
            const auto &old = it->second.m_command;
            if (old.m_cmdId == kLvx2CmdSet && old.m_length == 33 &&
                livox2::u16(old.m_data + 4) == key)
            {
                it = m_pending.erase(it);
            }
            else
            {
                ++it;
            }
        }
        LIVOX2_CMD cmd;
        cmd.init(kLvx2CmdSet, kLvx2CmdReq, 0);
        cmd.addData(static_cast<uint16_t>(1));
        cmd.addData(static_cast<uint16_t>(0));
        cmd.addData(key);
        cmd.addData(static_cast<uint16_t>(1));
        cmd.addData(value);
        sendCommand(cmd);
    }

    void w_Livox2::setLvxHost()
    {
        LIVOX2_CMD cmd;
        cmd.init(kLvx2CmdSet, kLvx2CmdReq, 0);
        cmd.addData(static_cast<uint16_t>(3));
        cmd.addData(static_cast<uint16_t>(0));
        const uint16_t keys[] = {kKeyStateInfoHostIpCfg, kKeyLidarPointDataHostIpCfg,
                                 kKeyLidarImuHostIpCfg};
        const uint16_t ports[] = {m_lvxCfg.m_hostPortState, m_lvxCfg.m_hostPortPCL,
                                  m_lvxCfg.m_hostPortIMU};
        constexpr uint16_t kSourcePorts[] = {56200, 56300, 56400};
        for (int i = 0; i < 3; ++i)
        {
            cmd.addData(keys[i]);
            cmd.addData(static_cast<uint16_t>(8));
            cmd.addData(&m_hostIP, 4);
            cmd.addData(ports[i]);
            cmd.addData(kSourcePorts[i]);
        }
        sendCommand(cmd);
    }

    void w_Livox2::configureDevice()
    {
        setLvxHost();
        setLvxByte(kKeyPclDataType, m_lvxCfg.m_pclDataType);
        setLvxByte(kKeyPatternMode, m_lvxCfg.m_patternMode);
        setLvxByte(kKeyDetectMode, m_lvxCfg.m_detectMode);
        setLvxByte(kKeyImuDataEn, m_lvxCfg.m_imuDataEn);
        setLvxByte(kKeyWorkMode, m_lvxCfg.m_workMode);
    }

    void w_Livox2::getLvxConfig()
    {
        // Mid-360 rejects an entire GET containing unsupported HAP-only keys
        // (notably frame rate, boot mode and point-send enable).
        const uint16_t keys[] = {kKeyPclDataType, kKeyPatternMode,
                                 kKeyStateInfoHostIpCfg,
                                 kKeyLidarPointDataHostIpCfg,
                                 kKeyLidarImuHostIpCfg, kKeyDetectMode,
                                 kKeyWorkMode, kKeyImuDataEn,
                                 kKeyCurWorkState, kKeyLidarDiagStatus};
        LIVOX2_CMD cmd;
        cmd.init(kLvx2CmdGet, kLvx2CmdReq, 0);
        cmd.addData(static_cast<uint16_t>(sizeof(keys) / sizeof(keys[0])));
        cmd.addData(static_cast<uint16_t>(0));
        for (const auto key : keys)
        {
            cmd.addData(key);
        }
        sendCommand(cmd);
    }

    void w_Livox2::handleCtrlCmdAck(const LIVOX2_CMD &cmd)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        if (cmd.m_cmdId == kLvx2CmdPush)
        {
            handlePushCmd(cmd);
            return;
        }
        if (cmd.m_cmdType != kLvx2CmdAck || cmd.m_length < 27)
        {
            return;
        }
        auto found = m_pending.find(cmd.m_seqNum);
        if (found == m_pending.end() || found->second.m_command.m_cmdId != cmd.m_cmdId)
        {
            return;
        }
        m_pending.erase(found);
        m_lastRx = getTns();
        if (cmd.m_data[0])
        {
            ++m_commandErrors;
            if (cmd.m_cmdId == kLvx2CmdSet)
            {
                m_configFailed = true;
            }
            m_lastError = "LiDAR returned code " + std::to_string(cmd.m_data[0]) + " for command " +
                          std::to_string(cmd.m_cmdId);
            if (cmd.m_cmdId == kLvx2CmdSet)
            {
                m_lastError += ", key " + std::to_string(livox2::u16(cmd.m_data + 1));
            }
            return;
        }
        if (cmd.m_cmdId == kLvx2CmdGet)
        {
            handleInfo(cmd.m_data + 3, cmd.m_length - 27, livox2::u16(cmd.m_data + 1));
        }
        bool setting = false;
        for (const auto &entry : m_pending)
        {
            setting |= entry.second.m_command.m_cmdId == kLvx2CmdSet;
        }
        if (!setting && !m_configFailed)
        {
            m_lvxState = lvxState_work;
        }
    }

    void w_Livox2::handleInfo(const uint8_t *data, size_t length, uint16_t count)
    {
        // Validate the entire TLV list before exposing any of its values.
        size_t offset = 0;
        for (uint16_t entryIdx = 0; entryIdx < count; ++entryIdx)
        {
            if (offset + 4 > length)
            {
                ++m_invalidPackets;
                return;
            }
            const size_t size = livox2::u16(data + offset + 2);
            if (size > length - offset - 4)
            {
                ++m_invalidPackets;
                return;
            }
            offset += 4 + size;
        }
        if (offset != length)
        {
            ++m_invalidPackets;
            return;
        }
        offset = 0;
        for (uint16_t entryIdx = 0; entryIdx < count; ++entryIdx)
        {
            const uint16_t key = livox2::u16(data + offset);
            const uint16_t size = livox2::u16(data + offset + 2);
            const uint8_t *value = data + offset + 4;
            const std::pair<uint16_t, const char *> byteKeys[] = {
                {kKeyPclDataType, "lvxPCLDataType"},
                {kKeyPatternMode, "lvxPatternMode"},
                {kKeyDetectMode, "lvxDetectMode"},
                {kKeyWorkMode, "lvxWorkMode"},
                {kKeyImuDataEn, "lvxIMUDataEn"}, {kKeyCurWorkState, "workState"}};
            for (const auto &field : byteKeys)
            {
                if (key == field.first && size >= 1)
                {
                    m_observed[field.second] = value[0];
                }
            }
            if (key >= kKeyStateInfoHostIpCfg && key <= kKeyLidarImuHostIpCfg && size == 8)
            {
                uint32_t address;
                memcpy(&address, value, 4);
                m_observed[std::to_string(key)] = {
                    {"ip", ipString(address)}, {"port", livox2::u16(value + 4)}};
            }
            if (key == kKeyLidarDiagStatus && size >= 2)
            {
                m_observed["diagnosticStatus"] = livox2::u16(value);
            }
            if (key == kKeyHmsCode)
            {
                m_observed["hms"] = vector<uint8_t>(value, value + size);
            }
            offset += 4 + size;
        }
    }

    void w_Livox2::handlePushCmd(const LIVOX2_CMD &cmd)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        if (cmd.m_cmdId != kLvx2CmdPush || cmd.m_length < 28)
        {
            return;
        }
        handleInfo(cmd.m_data + 4, cmd.m_length - 28, livox2::u16(cmd.m_data));
        if (m_lvxState != lvxState_deviceQuery)
        {
            m_lastRx = getTns();
        }
    }

    void w_Livox2::handlePointCloudData(const LIVOX2_DATA &data)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        if (!m_pPCLout || data.m_dataType == kLivoxLidarImuData)
        {
            return;
        }
        const uint64_t stamp = livox2::u64(data.m_timestamp);
        m_lastRx = getTns();
        ++m_pointPackets;
        if (m_tLastPCL && stamp <= m_tLastPCL)
        {
            ++m_outOfOrderPackets;
        }
        m_tLastPCL = stamp;
        const size_t stride = livox2::pointSize(data.m_dataType);
        vector<GEOMETRY_POINT> points;
        points.reserve(data.m_dotNum);
        const Isometry3f pose = m_pTf ? m_pTf->getPoseCombinedf() : Isometry3f::Identity();
        for (size_t pointIdx = 0; pointIdx < data.m_dotNum; ++pointIdx)
        {
            const uint8_t *bytes = data.m_data + pointIdx * stride;
            Vector3f position;
            uint8_t reflectivity;
            if (data.m_dataType == kLivoxLidarCartesianCoordinateHighData)
            {
                LivoxLidarCartesianHighRawPoint point;
                memcpy(&point, bytes, sizeof(point));
                position = Vector3f(point.x, point.y, point.z) * 0.001f;
                reflectivity = point.reflectivity;
            }
            else if (data.m_dataType == kLivoxLidarCartesianCoordinateLowData)
            {
                LivoxLidarCartesianLowRawPoint point;
                memcpy(&point, bytes, sizeof(point));
                position = Vector3f(point.x, point.y, point.z) * 0.01f;
                reflectivity = point.reflectivity;
            }
            else if (data.m_dataType == kLivoxLidarSphericalCoordinateData)
            {
                LivoxLidarSpherPoint point;
                memcpy(&point, bytes, sizeof(point));
                if (point.theta > 18000 || point.phi > 36000)
                {
                    continue;
                }
                const float theta = point.theta * (static_cast<float>(M_PI) / 18000.0f);
                const float phi = point.phi * (static_cast<float>(M_PI) / 18000.0f);
                const float distance = point.depth * 0.001f;
                position = Vector3f(distance * std::sin(theta) * std::cos(phi),
                    distance * std::sin(theta) * std::sin(phi), distance * std::cos(theta));
                reflectivity = point.reflectivity;
            }
            else
            {
                return;
            }
            const float distance2 = position.squaredNorm();
            if (!position.allFinite() || distance2 <= 0 ||
                distance2 < m_vRangeD.x() * m_vRangeD.x() ||
                distance2 > m_vRangeD.y() * m_vRangeD.y())
            {
                continue;
            }
            GEOMETRY_POINT point;
            point.m_vP = pose * position;
            point.m_vC =
                m_bReflectivity ? Vector3f::Constant(reflectivity / 255.0f) : m_vColorDefault;
            point.m_tStamp = livox2::pointTime(stamp, data.m_timeInterval, data.m_dotNum, pointIdx);
            points.push_back(point);
            ++m_points;
        }
        m_pPCLout->add(points);
    }

    void w_Livox2::handleIMUData(const LIVOX2_DATA &data)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        if (!m_lvxCfg.m_imuDataEn || data.m_dataType != kLivoxLidarImuData)
        {
            return;
        }
        const uint64_t first = livox2::u64(data.m_timestamp);
        for (size_t sampleIdx = 0; sampleIdx < data.m_dotNum; ++sampleIdx)
        {
            LivoxLidarImuRawPoint imu;
            memcpy(&imu, data.m_data + sampleIdx * sizeof(imu), sizeof(imu));
            const uint64_t stamp =
                livox2::pointTime(first, data.m_timeInterval, data.m_dotNum, sampleIdx);
            const Vector3f acc = Vector3f(imu.acc_x, imu.acc_y, imu.acc_z) * 9.80665f;
            const Vector3f gyro(imu.gyro_x, imu.gyro_y, imu.gyro_z);
            if (!acc.allFinite() || !gyro.allFinite())
            {
                ++m_invalidPackets;
                continue;
            }
            if (m_tIMU && stamp <= m_tIMU)
            {
                ++m_outOfOrderPackets;
                if (m_tIMU - stamp < kNsPerSec)
                {
                    continue;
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
    }

    json w_Livox2::configValues() const
    {
        return {{"lvxSN", m_lvxSN},
                {"lvxIP", ipString(m_lvxIP)},
                {"lvxHostIP", ipString(m_lvxCfg.m_hostIP)},
                {"lvxPortQuery", m_queryPort},
                {"lvxHostPortCmd", m_hostPortCmd},
                {"receiveBufferBytes", m_receiveBufferBytes},
                {"lvxHostPortState", m_lvxCfg.m_hostPortState},
                {"lvxHostPortPCL", m_lvxCfg.m_hostPortPCL},
                {"lvxHostPortIMU", m_lvxCfg.m_hostPortIMU},
                {"lvxPCLDataType", m_lvxCfg.m_pclDataType},
                {"lvxPatternMode", m_lvxCfg.m_patternMode},
                {"lvxFrameRate", m_lvxCfg.m_frameRate},
                {"lvxDetectMode", m_lvxCfg.m_detectMode},
                {"lvxWorkModeAfterBoot", m_lvxCfg.m_workModeAfterBoot},
                {"lvxWorkMode", m_lvxCfg.m_workMode},
                {"lvxIMUDataEn", m_lvxCfg.m_imuDataEn},
                {"bIMUPreview", m_bIMUPreview},
                {"bIMUStab", m_bIMUStab},
                {"bReflectivity", m_bReflectivity},
                {"tOutSec", m_timeoutNs / kNsPerSec},
                {"vColorDefault", {m_vColorDefault.x(), m_vColorDefault.y(), m_vColorDefault.z()}},
                {"vRangeD", {m_vRangeD.x(), m_vRangeD.y()}}};
    }

    json w_Livox2::controlSchema() const
    {
        json schema = json::object();
        schema["lvxPCLDataType"] = {{"type", "integer"}, {"label", "Point format"},
            {"choices", choices({{1, "Cartesian 32-bit (mm)"}, {2, "Cartesian 16-bit (cm)"},
                                 {3, "Spherical"}})}};
        schema["lvxPatternMode"] = {{"type", "integer"},
                                    {"label", "Scan pattern"},
                                    {"choices", choices({{0, "Non-repetitive (Mid-360)"}})}};
        schema["lvxDetectMode"] = {{"type", "integer"},
                                   {"label", "Detection"},
                                   {"choices", choices({{0, "Normal"}, {1, "Sensitive"}})}};
        schema["lvxWorkMode"] = {
            {"type", "integer"},
            {"label", "Work mode"},
            {"choices", choices({{1, "Sampling"}, {2, "Idle"}, {9, "Ready"}})}};
        schema["lvxIMUDataEn"] = {{"type", "integer"},
                                  {"label", "IMU output"},
                                  {"choices", choices({{0, "Disabled"}, {1, "Enabled"}})}};
        schema["tOutSec"] = {
            {"type", "integer"}, {"label", "Disconnect timeout (s)"}, {"min", 1}, {"max", 120}};
        schema["bIMUPreview"] = {
            {"type", "bool"},
            {"label", "Enable IMU preview"},
            {"description",
             "Compute viewer orientation and graphs; raw d_IMUStream output is independent"}};
        schema["bIMUStab"] = {
            {"type", "bool"}, {"label", "Stabilize cloud roll/pitch"},
            {"description",
                "Requires Enable IMU preview. Leave disabled for SLAM; SLAM performs its own IMU fusion"}};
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
        schema["lvxIP"]["description"] =
            "LiDAR IPv4 address; used for discovery, commands and incoming packet filtering";
        schema["lvxHostIP"]["description"] =
            "Local IPv4 address; 0.0.0.0 automatically selects the route to lvxIP";
        for (const char *key : {"lvxPortQuery", "lvxHostPortCmd", "lvxHostPortState",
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
        for (const char *key : {"lvxFrameRate", "lvxWorkModeAfterBoot"})
        {
            schema[key] = {
                {"type", "integer"},
                {"readOnly", true},
                {"description", "Legacy HAP setting; unsupported and unused on Mid-360"}};
        }
        return schema;
    }

    json w_Livox2::imuValues() const
    {
        IMUPreview::Snapshot sample;
        if (m_bIMUPreview)
        {
            sample = m_imuPreview.snapshot();
        }
        const uint64_t now = getTns();
        const bool open = m_lvxState != lvxState_deviceQuery;
        const bool available = m_bIMUPreview && open && m_lvxCfg.m_imuDataEn && sample.m_tGyro &&
                               m_lastIMURx && now - m_lastIMURx < kNsPerSec / 2;
        return {{"enabled", static_cast<bool>(m_lvxCfg.m_imuDataEn)},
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

    bool w_Livox2::applyConfig(const json &patch, bool live, json &errors)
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
                errors[key] = "Edit the JSON configuration and restart";
                continue;
            }
            bool valid = true;
            if (key == "lvxSN")
            {
                valid = value.is_string() && value.get<string>().size() <= 16;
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
        const char *ports[] = {"lvxHostPortCmd", "lvxHostPortState", "lvxHostPortPCL",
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
        m_queryPort = next.at("lvxPortQuery");
        m_hostPortCmd = next.at("lvxHostPortCmd");
        m_receiveBufferBytes = next.at("receiveBufferBytes");
        m_lvxCfg.m_hostPortState = next.at("lvxHostPortState");
        m_lvxCfg.m_hostPortPCL = next.at("lvxHostPortPCL");
        m_lvxCfg.m_hostPortIMU = next.at("lvxHostPortIMU");
        m_lvxCfg.m_pclDataType = next.at("lvxPCLDataType");
        m_lvxCfg.m_patternMode = next.at("lvxPatternMode");
        m_lvxCfg.m_detectMode = next.at("lvxDetectMode");
        m_lvxCfg.m_workMode = next.at("lvxWorkMode");
        m_lvxCfg.m_imuDataEn = next.at("lvxIMUDataEn");
        m_lvxCfg.m_frameRate = next.at("lvxFrameRate");
        m_lvxCfg.m_workModeAfterBoot = next.at("lvxWorkModeAfterBoot");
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
        if (live && m_lvxState != lvxState_deviceQuery)
        {
            const std::pair<const char *, uint16_t> keys[] = {{"lvxPCLDataType", kKeyPclDataType},
                {"lvxPatternMode", kKeyPatternMode}, {"lvxDetectMode", kKeyDetectMode},
                {"lvxWorkMode", kKeyWorkMode}, {"lvxIMUDataEn", kKeyImuDataEn}};
            if (m_configFailed && !patch.empty())
            {
                // The desired values remain visible after a device rejection.
                // An explicit retry (including the same values) must reapply
                // ALL desired settings before reporting configuration success.
                // This also prevents an unrelated edit from hiding a failure.
                for (auto it = m_pending.begin(); it != m_pending.end();)
                {
                    if (it->second.m_command.m_cmdId == kLvx2CmdSet)
                    {
                        it = m_pending.erase(it);
                    }
                    else
                    {
                        ++it;
                    }
                }
                m_configFailed = false;
                m_lastError.clear();
                m_lvxState = lvxState_init;
                configureDevice();
            }
            else
            {
                bool changes = false;
                for (const auto &key : keys)
                {
                    changes |= before.at(key.first) != next.at(key.first);
                }
                if (changes)
                {
                    m_lastError.clear();
                }
                for (const auto &key : keys)
                {
                    if (before.at(key.first) != next.at(key.first))
                    {
                        setLvxByte(key.second, next.at(key.first).get<uint8_t>());
                    }
                }
            }
        }
        return true;
    }
}
