#ifdef OPENKAI_LIVOX2_TEST
#include "../../src/Sensor/LiDAR/Livox/Livox2/w_Livox2.h"

#include <cassert>
#include <chrono>
#include <iostream>
#include <poll.h>
#include <thread>

namespace kai
{
    struct Livox2TestAccess
    {
        static void outputs(w_Livox2 &driver, d_PCLStream &cloud, d_IMUStream &imu)
        {
            driver.m_pPCLout = &cloud;
            driver.m_pIMUout = &imu;
        }

        static void transform(w_Livox2 &driver, w_TransformRigid &transform)
        {
            driver.m_pTf = &transform;
        }

        static bool command(w_Livox2 &driver, const vector<uint8_t> &bytes, LIVOX2_CMD &result)
        {
            return driver.recvLivoxCmd(bytes.data(), bytes.size(), &result);
        }

        static bool data(w_Livox2 &driver, const vector<uint8_t> &bytes, LIVOX2_DATA &result)
        {
            return driver.recvLivoxData(bytes.data(), bytes.size(), &result);
        }

        static void points(w_Livox2 &driver, const LIVOX2_DATA &packet)
        {
            driver.handlePointCloudData(packet);
        }

        static void imu(w_Livox2 &driver, const LIVOX2_DATA &packet)
        {
            driver.handleIMUData(packet);
        }

        static json snapshot(w_Livox2 &driver)
        {
            return driver.imuValues();
        }

        // Inspect dormant state directly to detect accidental updates or resets while disabled.
        static IMUPreview::Snapshot previewState(w_Livox2 &driver)
        {
            return driver.m_imuPreview.snapshot();
        }

        static json schema(w_Livox2 &driver)
        {
            return driver.controlSchema();
        }

        static bool config(w_Livox2 &driver, const json &patch, json &errors)
        {
            return driver.applyConfig(patch, true, errors);
        }

        static json values(w_Livox2 &driver)
        {
            return driver.configValues();
        }

        static void queue(w_Livox2 &driver, uint16_t key, uint8_t value)
        {
            driver.setLvxByte(key, value);
        }

        static size_t pending(w_Livox2 &driver)
        {
            return driver.m_pending.size();
        }

        static uint32_t sequence(w_Livox2 &driver)
        {
            return driver.m_sequence;
        }

        static bool failed(w_Livox2 &driver)
        {
            return driver.m_configFailed;
        }

        static void connected(w_Livox2 &driver)
        {
            driver.m_lvxState = lvxState_work;
        }

        static vector<LIVOX2_CMD> pendingCommands(w_Livox2 &driver)
        {
            vector<LIVOX2_CMD> result;
            for (const auto &pending : driver.m_pending)
            {
                result.push_back(pending.second.m_command);
            }
            return result;
        }

        static void ack(w_Livox2 &driver, const LIVOX2_CMD &reply)
        {
            driver.handleCtrlCmdAck(reply);
        }

        static void info(w_Livox2 &driver, const vector<uint8_t> &tlv, uint16_t count)
        {
            driver.handleInfo(tlv.data(), tlv.size(), count);
        }

        static json observed(w_Livox2 &driver)
        {
            return driver.m_observed;
        }

        static bool offlineConfig(w_Livox2 &driver, const json &patch, json &errors)
        {
            return driver.applyConfig(patch, false, errors);
        }

        static bool open(w_Livox2 &driver)
        {
            string error;
            return driver.openSockets(error);
        }

        static void commandPort(w_Livox2 &driver, uint16_t port)
        {
            driver.m_lvxCmdPort = port;
        }

        static void service(w_Livox2 &driver, uint64_t now)
        {
            driver.service(now);
        }

        static void timers(w_Livox2 &driver, uint64_t now)
        {
            driver.m_lastRx = driver.m_lastQuery = now;
        }

        static uint64_t sent(w_Livox2 &driver)
        {
            return driver.m_pending.begin()->second.m_sent;
        }

        static void receiveQuery(w_Livox2 &driver)
        {
            driver.receive(w_Livox2::Query);
        }

        static json transport(w_Livox2 &driver)
        {
            std::lock_guard<std::recursive_mutex> lock(driver.m_mutex);
            bool socketsClosed = true;
            for (int fd : driver.m_sockets)
            {
                socketsClosed &= fd < 0;
            }
            return {{"state", driver.m_lvxState},
                    {"closed", socketsClosed},
                    {"error", driver.m_lastError},
                    {"pointPackets", driver.m_pointPackets},
                    {"imuSamples", driver.m_imuSamples},
                    {"invalidPackets", driver.m_invalidPackets},
                    {"outOfOrderPackets", driver.m_outOfOrderPackets},
                    {"commandRetries", driver.m_commandRetries},
                    {"commandErrors", driver.m_commandErrors},
                    {"pending", driver.m_pending.size()},
                    {"observed", driver.m_observed}};
        }
    };
}

namespace
{
    using namespace kai;
    using Access = Livox2TestAccess;

    struct Datagram
    {
        vector<uint8_t> m_bytes;
        sockaddr_in m_source{};
    };

    class UdpEndpoint
    {
    public:
        explicit UdpEndpoint(const char *ip = "127.0.0.1", uint16_t port = 0)
        {
            m_fd = ::socket(AF_INET, SOCK_DGRAM, 0);
            assert(m_fd >= 0);
            m_address.sin_family = AF_INET;
            m_address.sin_port = htons(port);
            assert(inet_pton(AF_INET, ip, &m_address.sin_addr) == 1);
            assert(::bind(m_fd, reinterpret_cast<sockaddr *>(&m_address), sizeof(m_address)) == 0);
            socklen_t size = sizeof(m_address);
            assert(::getsockname(m_fd, reinterpret_cast<sockaddr *>(&m_address), &size) == 0);
        }

        ~UdpEndpoint()
        {
            close();
        }

        UdpEndpoint(const UdpEndpoint &) = delete;
        UdpEndpoint &operator=(const UdpEndpoint &) = delete;

        uint16_t port() const
        {
            return ntohs(m_address.sin_port);
        }

        void close()
        {
            if (m_fd >= 0)
            {
                ::close(m_fd);
            }
            m_fd = -1;
        }

        void send(const vector<uint8_t> &bytes, const sockaddr_in &destination)
        {
            assert(::sendto(m_fd, bytes.data(), bytes.size(), 0,
                            reinterpret_cast<const sockaddr *>(&destination),
                            sizeof(destination)) == static_cast<ssize_t>(bytes.size()));
        }

        void send(const vector<uint8_t> &bytes, uint16_t hostPort)
        {
            sockaddr_in destination{};
            destination.sin_family = AF_INET;
            destination.sin_port = htons(hostPort);
            destination.sin_addr.s_addr = inet_addr("127.0.0.1");
            send(bytes, destination);
        }

        void broadcast(const vector<uint8_t> &bytes, uint16_t hostPort)
        {
            constexpr int kEnabled = 1;
            assert(::setsockopt(m_fd, SOL_SOCKET, SO_BROADCAST, &kEnabled, sizeof(kEnabled)) == 0);
            sockaddr_in destination{};
            destination.sin_family = AF_INET;
            destination.sin_port = htons(hostPort);
            destination.sin_addr.s_addr = inet_addr("127.255.255.255");
            send(bytes, destination);
        }

        Datagram receive()
        {
            pollfd descriptor{m_fd, POLLIN, 0};
            assert(::poll(&descriptor, 1, 2000) == 1 && (descriptor.revents & POLLIN));
            Datagram datagram;
            datagram.m_bytes.resize(65536);
            socklen_t size = sizeof(datagram.m_source);
            const ssize_t received =
                ::recvfrom(m_fd, datagram.m_bytes.data(), datagram.m_bytes.size(), 0,
                           reinterpret_cast<sockaddr *>(&datagram.m_source), &size);
            assert(received >= 0);
            datagram.m_bytes.resize(static_cast<size_t>(received));
            return datagram;
        }

        bool empty() const
        {
            pollfd descriptor{m_fd, POLLIN, 0};
            return ::poll(&descriptor, 1, 0) == 0;
        }

    private:
        int m_fd = -1;
        sockaddr_in m_address{};
    };

    struct DriverFixture
    {
        explicit DriverFixture(uint16_t queryPort, const char *hostIP = "0.0.0.0")
        {
            // Reserve all ports together so the kernel cannot choose one twice.
            UdpEndpoint command;
            UdpEndpoint state;
            UdpEndpoint point;
            UdpEndpoint inertial;
            m_commandPort = command.port();
            m_statePort = state.port();
            m_pointPort = point.port();
            m_imuPort = inertial.port();
            m_config.setJson({{"name", "livox-local-test"}, {"class", "w_Livox2"},
                {"lvxIP", "127.0.0.2"}, {"lvxHostIP", hostIP}, {"lvxPortQuery", queryPort},
                {"lvxHostPortCmd", m_commandPort}, {"lvxHostPortState", m_statePort},
                {"lvxHostPortPCL", m_pointPort}, {"lvxHostPortIMU", m_imuPort}});
            m_driver.Base::setConfig(&m_config, m_config.getJson());
            assert(m_driver.loadConfig());
            Access::outputs(m_driver, m_cloud, m_imu);
        }

        JsonCfg m_config;
        d_PCLStream m_cloud;
        d_IMUStream m_imu;
        w_Livox2 m_driver;
        uint16_t m_commandPort;
        uint16_t m_statePort;
        uint16_t m_pointPort;
        uint16_t m_imuPort;
    };

    template <class Predicate>
    void await(Predicate predicate)
    {
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        while (!predicate() && std::chrono::steady_clock::now() < end)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        assert(predicate());
    }

    vector<uint8_t> wire(LIVOX2_CMD command)
    {
        command.calcCRC();
        const auto *bytes = reinterpret_cast<const uint8_t *>(&command);
        return vector<uint8_t>(bytes, bytes + command.m_length);
    }

    bool hostCommand(const vector<uint8_t> &bytes, LIVOX2_CMD &command)
    {
        if (bytes.size() < 24 || bytes.size() > 1368 || bytes[0] != 0xaa || bytes[1] != 0 ||
            livox2::u16(bytes.data() + 2) != bytes.size() || bytes[10] != kLvx2CmdReq ||
            bytes[11] != 0)
        {
            return false;
        }
        if (CRC::Calculate(bytes.data(), 18, CRC::CRC_16_CCITTFALSE()) !=
                livox2::u16(bytes.data() + 18) ||
            (bytes.size() == 24 ? 0
                                : CRC::Calculate(bytes.data() + 24, bytes.size() - 24,
                                                 CRC::CRC_32())) != livox2::u32(bytes.data() + 20))
        {
            return false;
        }
        memset(&command, 0, sizeof(command));
        memcpy(&command, bytes.data(), bytes.size());
        return true;
    }

    void put(vector<uint8_t> &data, size_t offset, uint64_t value, size_t size)
    {
        for (size_t i = 0; i < size; ++i)
        {
            data[offset + i] = static_cast<uint8_t>(value >> (8 * i));
        }
    }

    vector<uint8_t> packet(uint8_t type, uint16_t count, uint64_t stamp, bool withCRC = true)
    {
        vector<uint8_t> bytes(36 + livox2::pointSize(type) * count);
        put(bytes, 1, bytes.size(), 2);
        put(bytes, 3, 100, 2);
        put(bytes, 5, count, 2);
        bytes[10] = type;
        put(bytes, 28, stamp, 8);
        if (withCRC)
        {
            put(bytes, 24, CRC::Calculate(bytes.data() + 28, bytes.size() - 28, CRC::CRC_32()), 4);
        }
        return bytes;
    }

    void testProtocol()
    {
        w_Livox2 driver;
        LIVOX2_DATA data;
        LIVOX2_CMD command;
        auto bytes = packet(1, 96, 1000000000);
        assert(Livox2TestAccess::data(driver, bytes, data));
        for (size_t size = 0; size < bytes.size(); ++size)
        {
            assert(!livox2::validData(bytes.data(), size));
        }
        auto corrupt = bytes;
        corrupt.back() ^= 1;
        assert(!livox2::validData(corrupt.data(), corrupt.size()));
        put(corrupt, 24, 0, 4);
        assert(livox2::validData(corrupt.data(), corrupt.size()));
        corrupt[10] = 4;
        assert(!livox2::validData(corrupt.data(), corrupt.size()));
        corrupt = bytes;
        put(corrupt, 5, 65535, 2);
        assert(!livox2::validData(corrupt.data(), corrupt.size()));
        corrupt = bytes;
        put(corrupt, 28, UINT64_MAX, 8);
        assert(!livox2::validData(corrupt.data(), corrupt.size(), false));
        const auto zeroPoints = packet(1, 3, 0);
        const auto zeroImu = packet(0, 1, 0);
        assert(livox2::validData(zeroPoints.data(), zeroPoints.size()));
        assert(!livox2::validData(zeroImu.data(), zeroImu.size()));
        auto imu = packet(0, 1, 1000000000);
        assert(livox2::validData(imu.data(), imu.size()));
        put(imu, 24, 0, 4);
        assert(!livox2::validData(imu.data(), imu.size()));
        assert(livox2::pointTime(100, 4750, 96, 95) == 475100);
        assert(livox2::pointTime(100, 4750, 96, 1) == 5100);
        assert(livox2::pointTime(100, 4750, 1, 0) == 100);

        command.init(kLvx2CmdGet, kLvx2CmdAck, 42);
        command.m_senderType = 1;
        command.addData(static_cast<uint8_t>(0));
        command.addData(static_cast<uint16_t>(0));
        command.calcCRC();
        bytes.assign(reinterpret_cast<uint8_t *>(&command),
                     reinterpret_cast<uint8_t *>(&command) + command.m_length);
        LIVOX2_CMD received;
        assert(Livox2TestAccess::command(driver, bytes, received));
        assert(received.m_seqNum == 42);
        for (size_t size = 0; size < bytes.size(); ++size)
        {
            assert(!livox2::validCommand(bytes.data(), size));
        }
        bytes[12] ^= 1;
        assert(!Livox2TestAccess::command(driver, bytes, received));
        command.init(kLvx2CmdDiscover, kLvx2CmdReq, 1);
        for (const char c : command.m_rsvd)
        {
            assert(c == 0);
        }
        for (int i = 0; i < kLvx2DataSize; ++i)
        {
            command.addData(static_cast<uint8_t>(0));
        }
        bool bounded = false;
        try
        {
            command.addData(static_cast<uint8_t>(0));
        }
        catch (const std::length_error &)
        {
            bounded = true;
        }
        assert(bounded);
    }

    LIVOX2_DATA points(w_Livox2 &driver, uint8_t type, uint64_t stamp)
    {
        auto bytes = packet(type, 3, stamp, false);
        if (type == 1)
        {
            LivoxLidarCartesianHighRawPoint raw[3] = {
                {1000, 0, 0, 255, 0}, {0, 0, 0, 60, 0}, {0, 2000, 0, 128, 0}};
            memcpy(bytes.data() + 36, raw, sizeof(raw));
        }
        else if (type == 2)
        {
            LivoxLidarCartesianLowRawPoint raw[3] = {
                {100, 0, 0, 255, 0}, {0, 0, 0, 60, 0}, {0, 200, 0, 128, 0}};
            memcpy(bytes.data() + 36, raw, sizeof(raw));
        }
        else
        {
            LivoxLidarSpherPoint raw[3] = {
                {1000, 9000, 0, 255, 0}, {0, 0, 0, 60, 0}, {2000, 9000, 9000, 128, 0}};
            memcpy(bytes.data() + 36, raw, sizeof(raw));
        }
        LIVOX2_DATA result;
        assert(Livox2TestAccess::data(driver, bytes, result));
        return result;
    }

    void testCloud()
    {
        for (uint8_t type = 1; type <= 3; ++type)
        {
            w_TransformRigid transform;
            transform.setTranslation(5, -3, 2);
            transform.setAngles(0, 0, M_PI / 2);
            d_PCLStream cloud;
            d_IMUStream imu;
            w_Livox2 driver;
            Livox2TestAccess::outputs(driver, cloud, imu);
            Livox2TestAccess::transform(driver, transform);
            constexpr uint64_t kStartNs = 10000000000ULL;
            vector<GEOMETRY_POINT> actual;
            const uint64_t before = getTns();
            Livox2TestAccess::points(driver, points(driver, type, kStartNs));
            assert(cloud.get(actual, 0) >= before &&
                   actual.size() == 2); // first packet is published immediately
            assert(cloud.get(actual, 0) != kStartNs); // stream freshness uses the host clock
            assert((actual[0].m_vP - Vector3f(5, -2, 2)).norm() < 1e-5f);
            assert((actual[1].m_vP - Vector3f(3, -3, 2)).norm() < 1e-5f);
            assert(actual[0].m_tStamp == kStartNs);
            assert(actual[1].m_tStamp == kStartNs + 10000);
            assert(actual[0].m_vC.x() == 1.0f);
            cloud.clear(5); // shared ring capacity replaces driver frame limits
            Livox2TestAccess::points(driver, points(driver, type, kStartNs));
            Livox2TestAccess::points(driver, points(driver, type, kStartNs));
            cloud.get(actual, 0);
            assert(actual.size() == 4 && actual[0].m_tStamp == kStartNs &&
                   actual[2].m_tStamp == kStartNs);
            Livox2TestAccess::points(driver, points(driver, type, kStartNs - 100));
            cloud.get(actual, 0);
            assert(actual.size() == 5 && actual[0].m_tStamp == kStartNs + 10000);
            assert(actual[3].m_tStamp == kStartNs - 100 && actual[4].m_tStamp == kStartNs + 9900);
            cloud.get(actual, kStartNs);
            assert(actual.size() == 3); // consumers select their temporal window
            const auto invalidBefore = Access::transport(driver).at("invalidPackets");
            Livox2TestAccess::points(driver, points(driver, type, 0));
            cloud.get(actual, 0);
            assert(actual.size() == 4 && actual[0].m_tStamp == kStartNs + 10000);
            assert(actual.back().m_tStamp ==
                   10000); // zero packet accepted; zero point omitted by the read cursor
            assert(Access::transport(driver).at("pointPackets") == 5);
            assert(Access::transport(driver).at("invalidPackets") == invalidBefore);
            json errors;
            assert(Livox2TestAccess::config(driver, {{"vRangeD", {100, 101}}}, errors));
            Livox2TestAccess::points(driver, points(driver, type, kStartNs + 200000000));
            Livox2TestAccess::points(driver, points(driver, type, kStartNs + 300000000));
            cloud.get(actual, 0);
            assert(actual.size() == 4); // filtered packets append no points
            driver.clear();
            cloud.get(actual, 0);
            assert(actual.empty());
        }
    }

    vector<uint8_t> imuBytes(uint64_t stamp)
    {
        auto bytes = packet(0, 1, stamp);
        LivoxLidarImuRawPoint raw{0.1f, -0.2f, 0.3f, 0, 0, 1};
        memcpy(bytes.data() + 36, &raw, sizeof(raw));
        put(bytes, 24, CRC::Calculate(bytes.data() + 28, bytes.size() - 28, CRC::CRC_32()), 4);
        return bytes;
    }

    LIVOX2_DATA imuPacket(w_Livox2 &driver, uint64_t stamp)
    {
        const auto bytes = imuBytes(stamp);
        LIVOX2_DATA data;
        assert(Livox2TestAccess::data(driver, bytes, data));
        return data;
    }

    void testIMU()
    {
        d_PCLStream cloud;
        d_IMUStream imu;
        w_Livox2 driver;
        Livox2TestAccess::outputs(driver, cloud, imu);
        constexpr uint64_t kStampNs = 10000000000ULL;
        auto data = imuPacket(driver, kStampNs);
        Livox2TestAccess::imu(driver, data);
        Livox2TestAccess::imu(driver, data); // duplicate rejected
        Livox2TestAccess::imu(driver, points(driver, 1, kStampNs + 1)); // wrong stream type
        std::deque<d_IMUStream::IMU_DATA> gyro;
        std::deque<d_IMUStream::IMU_DATA> acc;
        imu.get(gyro, acc);
        assert(gyro.size() == 1 && acc.size() == 1);
        assert(gyro[0].m_tCaptureNs == kStampNs && acc[0].m_tCaptureNs == kStampNs);
        assert(std::abs(acc[0].m_value.z() - 9.80665f) < 1e-5f);
        assert(std::abs(gyro[0].m_value.y() + 0.2f) < 1e-5f);
        for (int i = 0; i < 10; ++i)
        {
            Livox2TestAccess::snapshot(driver);
        }
        imu.get(gyro, acc);
        assert(gyro.size() == 1); // preview does not consume SLAM input
        Livox2TestAccess::imu(driver, imuPacket(driver, kStampNs + 5000000));
        assert(Livox2TestAccess::snapshot(driver).at("orientationValid") ==
               false); // disconnected preview freshness
        Livox2TestAccess::imu(
            driver, imuPacket(driver, 1000000000)); // sensor clock restart clears old history
        imu.get(gyro, acc);
        assert(gyro.size() == 1 && gyro[0].m_tCaptureNs == 1000000000);
        json errors;
        assert(Livox2TestAccess::config(driver, {{"lvxIMUDataEn", 0}}, errors));
        Livox2TestAccess::imu(driver, imuPacket(driver, 1005000000));
        imu.get(gyro, acc);
        assert(gyro.empty() && acc.empty());
    }

    void testIMUPreview()
    {
        d_PCLStream cloud;
        d_IMUStream imu;
        w_Livox2 driver;
        Access::outputs(driver, cloud, imu);
        Access::connected(driver);
        assert(Access::values(driver).at("bIMUPreview") == false);
        const auto spec = Access::schema(driver).at("bIMUPreview");
        assert(spec.at("type") == "bool" && spec.at("label") == "Enable IMU preview");
        constexpr uint64_t kStampNs = 10000000000ULL;
        Access::imu(driver, imuPacket(driver, kStampNs));
        Access::imu(driver, imuPacket(driver, kStampNs + 5000000));
        Access::points(driver, points(driver, 1, kStampNs));
        vector<GEOMETRY_POINT> actual;
        cloud.get(actual, 0);
        assert(actual.size() == 2);
        std::deque<d_IMUStream::IMU_DATA> gyro;
        std::deque<d_IMUStream::IMU_DATA> acc;
        imu.get(gyro, acc);
        assert(gyro.size() == 2 && acc.size() == 2);
        auto state = Access::snapshot(driver);
        assert(state.at("enabled") == true && state.at("previewEnabled") == false);
        assert(state.at("available") == false && state.at("orientationValid") == false);
        assert(state.at("tGyro") == "0" && Access::previewState(driver).m_tGyro == 0);

        json errors;
        const auto before = Access::values(driver);
        assert(!Access::config(driver, {{"bIMUPreview", 1}, {"bReflectivity", false}}, errors));
        assert(errors.contains("bIMUPreview") && Access::values(driver) == before);
        assert(!Access::config(driver, {{"bIMUStab", true}, {"bReflectivity", false}}, errors));
        assert(errors.at("bIMUStab").get<string>().find("bIMUPreview=true") != string::npos);
        assert(Access::values(driver) == before);

        assert(Access::config(driver, {{"bIMUPreview", true}}, errors));
        cloud.get(actual, 0);
        assert(actual.size() == 2);
        state = Access::snapshot(driver);
        assert(state.at("previewEnabled") == true && state.at("available") == false);
        imu.get(gyro, acc);
        assert(gyro.size() == 2 && acc.size() == 2);
        Access::imu(driver,
                    imuPacket(driver, kStampNs + 5000000)); // toggling preserves raw deduplication
        imu.get(gyro, acc);
        assert(gyro.size() == 2);
        Access::imu(driver, imuPacket(driver, kStampNs + 10000000));
        state = Access::snapshot(driver);
        assert(state.at("available") == true && state.at("orientationValid") == false);
        Access::imu(driver, imuPacket(driver, kStampNs + 15000000));
        state = Access::snapshot(driver);
        assert(state.at("orientationValid") == true);
        assert(state.at("tGyro") == std::to_string(kStampNs + 15000000));
        for (int i = 0; i < 10; ++i)
        {
            Access::snapshot(driver);
        }
        imu.get(gyro, acc);
        assert(gyro.size() == 4 && acc.size() == 4);

        const auto active = Access::previewState(driver);
        assert(Access::config(driver, {{"bIMUPreview", false}}, errors));
        cloud.get(actual, 0);
        assert(actual.size() == 2);
        Access::imu(driver, imuPacket(driver, kStampNs + 20000000));
        state = Access::snapshot(driver);
        assert(state.at("previewEnabled") == false && state.at("available") == false);
        assert(state.at("orientationValid") == false && state.at("tGyro") == "0");
        imu.get(gyro, acc);
        assert(gyro.size() == 5 && acc.size() == 5);
        assert(gyro.back().m_tCaptureNs == kStampNs + 20000000 &&
               std::abs(acc.back().m_value.z() - 9.80665f) < 1e-5f);
        assert(Access::previewState(driver).m_tGyro == active.m_tGyro);
        assert(Access::config(driver, {{"lvxIMUDataEn", 0}}, errors));
        assert(Access::config(driver, {{"lvxIMUDataEn", 1}}, errors));
        Access::imu(driver, imuPacket(driver, kStampNs + 25000000));
        Access::imu(
            driver,
            imuPacket(driver, 1000000000)); // raw clock reset must not reset dormant preview
        imu.get(gyro, acc);
        assert(gyro.size() == 1 && gyro.front().m_tCaptureNs == 1000000000);
        driver.stop();
        const auto dormant = Access::previewState(driver);
        assert(dormant.m_tGyro == active.m_tGyro && dormant.m_tFusion == active.m_tFusion);
        assert(dormant.m_orientationValid &&
               dormant.m_quaternion.coeffs() == active.m_quaternion.coeffs());

        assert(Access::config(driver, {{"bIMUPreview", true}}, errors));
        state = Access::snapshot(driver);
        assert(state.at("tGyro") == "0" && state.at("orientationValid") == false);
        assert(Access::previewState(driver).m_tFusion == 0);
        imu.get(gyro, acc);
        assert(gyro.size() == 1 && acc.size() == 1);
        Access::connected(driver);
        Access::imu(driver, imuPacket(driver, 1005000000));
        assert(Access::snapshot(driver).at("orientationValid") == false);
        Access::imu(driver, imuPacket(driver, 1010000000));
        assert(Access::snapshot(driver).at("orientationValid") == true);

        assert(Access::config(driver, {{"bIMUStab", true}}, errors));
        const auto stabilized = Access::values(driver);
        assert(!Access::config(driver, {{"bIMUPreview", false}, {"bReflectivity", false}}, errors));
        assert(errors.contains("bIMUStab") && Access::values(driver) == stabilized);
        assert(Access::config(driver, {{"bIMUPreview", false}, {"bIMUStab", false}}, errors));
    }

    void testIMUPreviewPersistence()
    {
        JsonCfg config;
        config.setJson(
            {{"name", "livox-preview-test"}, {"class", "w_Livox2"}, {"lvxIP", "127.0.0.2"}});
        w_Livox2 driver;
        driver.Base::setConfig(&config, config.getJson());
        assert(driver.loadConfig() && driver.saveConfig(false));
        assert(config.getJson()->at("bIMUPreview") == false);
        json errors;
        assert(Access::config(driver, {{"bIMUPreview", true}}, errors));
        assert(driver.saveConfig(false) && config.getJson()->at("bIMUPreview") == true);
        w_Livox2 restored;
        restored.Base::setConfig(&config, config.getJson());
        assert(restored.loadConfig() && Access::values(restored).at("bIMUPreview") == true);
        assert(Access::snapshot(restored).at("available") == false);
    }

    void testConfigPreservesLinkedStreams()
    {
        JsonCfg config;
        config.setJson({{"name", "livox-config-test"}, {"class", "w_Livox2"},
                        {"lvxIP", "127.0.0.2"}, {"lvxIMUDataEn", 0}});
        d_PCLStream cloud;
        d_IMUStream imu;
        w_Livox2 driver;
        driver.Base::setConfig(&config, config.getJson());
        Access::outputs(driver, cloud, imu);
        imu.addGyro(Vector3f(1, 2, 3), 100);
        imu.addAcc(Vector3f(4, 5, 6), 100);
        GEOMETRY_POINT point;
        point.m_vP = Vector3f(7, 8, 9);
        point.m_tStamp = 100;
        cloud.add({point}, 100);
        const auto assertStreamsUnchanged = [&imu, &cloud, &point]
        {
            std::deque<d_IMUStream::IMU_DATA> gyro;
            std::deque<d_IMUStream::IMU_DATA> acc;
            assert(imu.get(gyro, acc) == 100 && gyro.size() == 1 && acc.size() == 1);
            assert(gyro[0].m_tCaptureNs == 100 && gyro[0].m_value.isApprox(Vector3f(1, 2, 3)));
            assert(acc[0].m_tCaptureNs == 100 && acc[0].m_value.isApprox(Vector3f(4, 5, 6)));
            vector<GEOMETRY_POINT> points;
            assert(cloud.get(points, 0) == 100 && points.size() == 1);
            assert(points[0].m_tStamp == 100 && points[0].m_vP.isApprox(point.m_vP));
        };
        assert(driver.loadConfig());
        assertStreamsUnchanged();
        assert(driver.saveConfig(false));
        assertStreamsUnchanged();
        (*config.getJson())["lvxIMUDataEn"] = 1;
        assert(driver.loadConfig());
        assertStreamsUnchanged();
        assert(Access::values(driver).at("lvxIMUDataEn") == 1);
        // Live changes still reset the stream when the sensor mode changes.
        json errors;
        assert(Access::config(driver, {{"lvxIMUDataEn", 0}}, errors));
        std::deque<d_IMUStream::IMU_DATA> gyro;
        std::deque<d_IMUStream::IMU_DATA> acc;
        imu.get(gyro, acc);
        assert(gyro.empty() && acc.empty());
    }

    void testConfigurationAndACK()
    {
        UdpEndpoint sink("127.0.0.2");
        DriverFixture fixture(sink.port());
        w_Livox2 &driver = fixture.m_driver;
        assert(Access::open(driver));
        Access::commandPort(driver, sink.port());
        const json before = Livox2TestAccess::values(driver);
        json errors;
        assert(!Livox2TestAccess::config(driver, {{"lvxPCLDataType", 99}, {"bReflectivity", false}},
                                         errors));
        assert(Livox2TestAccess::values(driver) == before); // validation is transactional
        assert(!Livox2TestAccess::config(driver, {{"lvxHostIP", "1.2.3.4"}}, errors));
        assert(!Livox2TestAccess::config(driver, {{"vRangeD", {10, 1}}}, errors));
        assert(!Livox2TestAccess::config(driver, {{"vColorDefault", {0, "bad", 1}}}, errors));
        assert(!Livox2TestAccess::config(driver, {{"lvxPatternMode", 1}}, errors));
        assert(Livox2TestAccess::config(driver, {{"lvxPCLDataType", 2}, {"bReflectivity", false}},
                                        errors));
        Livox2TestAccess::connected(driver);
        Livox2TestAccess::queue(driver, kKeyDetectMode, 1);
        const uint32_t old = Livox2TestAccess::sequence(driver);
        Livox2TestAccess::queue(driver, kKeyDetectMode, 0);
        assert(Livox2TestAccess::pending(driver) == 1);
        const uint32_t latest = Livox2TestAccess::sequence(driver);
        assert(latest != old);
        LIVOX2_CMD ack;
        ack.init(kLvx2CmdSet, kLvx2CmdAck, old);
        ack.addData(static_cast<uint8_t>(0));
        ack.addData(static_cast<uint16_t>(0));
        Livox2TestAccess::ack(driver, ack);
        assert(Livox2TestAccess::pending(driver) == 1); // stale ACK ignored
        ack.m_seqNum = latest;
        ack.m_data[0] = 0x20;
        Livox2TestAccess::ack(driver, ack);
        assert(Livox2TestAccess::failed(driver));
        assert(Livox2TestAccess::pending(driver) == 0);
        assert(Livox2TestAccess::config(driver, {{"lvxDetectMode", 0}},
                                        errors)); // retry identical desired value
        assert(Livox2TestAccess::pending(driver) == 6); // full config must be acknowledged
        for (const auto &pending : Livox2TestAccess::pendingCommands(driver))
        {
            ack.m_seqNum = pending.m_seqNum;
            ack.m_data[0] = livox2::u16(pending.m_data + 4) == kKeyDetectMode ? 0x20 : 0;
            Livox2TestAccess::ack(driver, ack);
        }
        assert(Livox2TestAccess::failed(driver));
        assert(Livox2TestAccess::pending(driver) == 0);
        assert(Livox2TestAccess::config(driver, {{"lvxIMUDataEn", 0}},
                                        errors)); // unrelated edit retries failed detect too
        const auto recovery = Livox2TestAccess::pendingCommands(driver);
        assert(recovery.size() == 6);
        bool retriesFailedKey = false;
        for (const auto &pending : recovery)
        {
            retriesFailedKey |= livox2::u16(pending.m_data + 4) == kKeyDetectMode;
            ack.m_seqNum = pending.m_seqNum;
            ack.m_data[0] = 0;
            Livox2TestAccess::ack(driver, ack);
        }
        assert(retriesFailedKey && !Livox2TestAccess::failed(driver) &&
               Livox2TestAccess::pending(driver) == 0);
        Livox2TestAccess::info(driver, {0, 0, 1, 0, 3, 1, 0, 255, 255}, 2);
        assert(Livox2TestAccess::observed(driver)
                   .empty()); // malformed TLV cannot partially update status
        Livox2TestAccess::info(driver, {0, 0, 1, 0, 3}, 1);
        assert(Livox2TestAccess::observed(driver).at("lvxPCLDataType") == 3);
    }

    LIVOX2_CMD discoveryReply(uint32_t sequence, uint16_t commandPort, const char *ip = "127.0.0.2")
    {
        LIVOX2_CMD reply;
        reply.init(kLvx2CmdDiscover, kLvx2CmdAck, sequence);
        reply.m_senderType = 1;
        vector<uint8_t> payload(24);
        payload[1] = 9;
        memcpy(payload.data() + 2, "LOCALHOST-MID360", 15);
        assert(inet_pton(AF_INET, ip, payload.data() + 18) == 1);
        put(payload, 22, commandPort, 2);
        reply.addData(payload.data(), payload.size());
        return reply;
    }

    void testOwnedSockets()
    {
        UdpEndpoint query("127.0.0.2");
        UdpEndpoint commands("127.0.0.2");
        UdpEndpoint sensor("127.0.0.2");
        UdpEndpoint other("127.0.0.3");
        DriverFixture fixture(query.port());
        w_Livox2 &driver = fixture.m_driver;
        assert(driver.start());
        const auto discovery = query.receive();
        LIVOX2_CMD request;
        assert(hostCommand(discovery.m_bytes, request));
        assert(request.m_cmdId == kLvx2CmdDiscover && request.m_cmdType == kLvx2CmdReq);
        assert(discovery.m_source.sin_addr.s_addr == inet_addr("127.0.0.1"));

        // Both the UDP sender and the advertised address must identify this sensor.
        other.send(wire(discoveryReply(request.m_seqNum, commands.port())), discovery.m_source);
        query.send(wire(discoveryReply(request.m_seqNum, commands.port(), "127.0.0.3")),
                   discovery.m_source);
        std::this_thread::sleep_for(std::chrono::milliseconds(40));
        assert(Access::transport(driver).at("state") == lvxState_deviceQuery);
        // Mid-360 discovery ACKs arrive by broadcast, requiring a wildcard query bind.
        query.broadcast(wire(discoveryReply(request.m_seqNum, commands.port())),
                        ntohs(discovery.m_source.sin_port));

        bool receivedHostConfig = false;
        for (int count = 0; count < 6; ++count)
        {
            const auto outgoing = commands.receive();
            LIVOX2_CMD command;
            assert(hostCommand(outgoing.m_bytes, command));
            assert(command.m_cmdId == kLvx2CmdSet && command.m_cmdType == kLvx2CmdReq);
            assert(ntohs(outgoing.m_source.sin_port) == fixture.m_commandPort);
            if (livox2::u16(command.m_data) == 3)
            {
                const uint16_t ports[] = {fixture.m_statePort, fixture.m_pointPort,
                                          fixture.m_imuPort};
                constexpr uint16_t kSourcePorts[] = {56200, 56300, 56400};
                const uint16_t keys[] = {kKeyStateInfoHostIpCfg, kKeyLidarPointDataHostIpCfg,
                                         kKeyLidarImuHostIpCfg};
                assert(command.m_length == 64);
                for (int i = 0; i < 3; ++i)
                {
                    const uint8_t *entry = command.m_data + 4 + i * 12;
                    assert(livox2::u16(entry) == keys[i] && livox2::u16(entry + 2) == 8);
                    assert(livox2::u32(entry + 4) == inet_addr("127.0.0.1"));
                    assert(livox2::u16(entry + 8) == ports[i]);
                    assert(livox2::u16(entry + 10) == kSourcePorts[i]);
                }
                receivedHostConfig = true;
            }
            LIVOX2_CMD ack;
            ack.init(command.m_cmdId, kLvx2CmdAck, command.m_seqNum);
            ack.m_senderType = 1;
            ack.addData(static_cast<uint8_t>(0));
            ack.addData(static_cast<uint16_t>(0));
            commands.send(wire(ack), outgoing.m_source);
        }
        assert(receivedHostConfig);
        await(
            [&driver]
            {
                return Access::transport(driver).at("state") == lvxState_work;
            });

        constexpr uint64_t kStampNs = 10000000000ULL;
        auto point = packet(1, 1, kStampNs, false);
        const LivoxLidarCartesianHighRawPoint raw{1000, 0, 0, 255, 0};
        memcpy(point.data() + 36, &raw, sizeof(raw));
        other.send(point, fixture.m_pointPort);
        sensor.send(imuBytes(kStampNs), fixture.m_pointPort); // Wrong data type for this port.
        sensor.send({1, 2, 3}, fixture.m_pointPort);
        auto oversized = packet(1, 96, kStampNs, false);
        oversized.resize(8192); // Its valid 1380-byte prefix must not survive datagram truncation.
        sensor.send(oversized, fixture.m_pointPort);
        sensor.send(point, fixture.m_pointPort);
        put(point, 28, kStampNs + 100000000, 8);
        sensor.send(point, fixture.m_pointPort);
        await(
            [&driver]
            {
                return Access::transport(driver).at("pointPackets") == 2;
            });
        vector<GEOMETRY_POINT> actual;
        assert(fixture.m_cloud.get(actual, 0) > 0 && actual.size() == 2);
        assert(actual[0].m_tStamp == kStampNs && actual[1].m_tStamp == kStampNs + 100000000);
        assert((actual[0].m_vP - Vector3f(1, 0, 0)).norm() < 1e-5f);

        other.send(imuBytes(kStampNs), fixture.m_imuPort);
        sensor.send(point, fixture.m_imuPort);
        sensor.send(imuBytes(kStampNs), fixture.m_imuPort);
        await(
            [&driver]
            {
                return Access::transport(driver).at("imuSamples") == 1;
            });
        std::deque<d_IMUStream::IMU_DATA> gyro;
        std::deque<d_IMUStream::IMU_DATA> acc;
        fixture.m_imu.get(gyro, acc);
        assert(gyro.size() == 1 && acc.size() == 1 && gyro[0].m_tCaptureNs == kStampNs);
        assert(std::abs(acc[0].m_value.z() - 9.80665f) < 1e-5f);
        assert(Access::transport(driver).at("outOfOrderPackets") == 0);
        assert(Access::transport(driver).at("invalidPackets").get<unsigned>() >= 4);

        LIVOX2_CMD push;
        push.init(kLvx2CmdPush, kLvx2CmdReq, 0);
        push.m_senderType = 1;
        push.addData(static_cast<uint16_t>(1));
        push.addData(static_cast<uint16_t>(0));
        push.addData(static_cast<uint16_t>(kKeyPclDataType));
        push.addData(static_cast<uint16_t>(1));
        push.addData(static_cast<uint8_t>(3));
        sensor.send(wire(push), fixture.m_statePort);
        await(
            [&driver]
            {
                return Access::transport(driver).at("observed").value("lvxPCLDataType", 0) == 3;
            });

        // Saving preserves automatic host selection, so moving to another NIC still works.
        assert(driver.saveConfig(false));
        assert(fixture.m_config.getJson()->at("lvxHostIP") == "0.0.0.0");
        driver.stop();
        driver.stop();
        const auto stopped = Access::transport(driver);
        assert(stopped.at("closed") == true && stopped.at("pending") == 0);
        assert(driver.start());
        fixture.m_imu.get(gyro, acc);
        assert(gyro.empty() && acc.empty());
        const auto restarted = query.receive();
        assert(hostCommand(restarted.m_bytes, request));
        assert(request.m_cmdId == kLvx2CmdDiscover);
        assert(Access::transport(driver).at("state") == lvxState_deviceQuery);
        driver.stop();
        UdpEndpoint releasedCommand("127.0.0.1", fixture.m_commandPort);
        UdpEndpoint releasedState("127.0.0.1", fixture.m_statePort);
        UdpEndpoint releasedPoint("127.0.0.1", fixture.m_pointPort);
        UdpEndpoint releasedImu("127.0.0.1", fixture.m_imuPort);
    }

    void testNetworkValidationAndBindFailure()
    {
        UdpEndpoint query("127.0.0.2");
        DriverFixture fixture(query.port(), "127.0.0.1");
        w_Livox2 &driver = fixture.m_driver;
        const json before = Access::values(driver);
        const json invalid[] = {
            {{"lvxIP", "0.0.0.0"}}, {{"lvxIP", "255.255.255.255"}}, {{"lvxIP", "239.1.2.3"}},
            {{"lvxHostIP", "not-an-ip"}}, {{"lvxPortQuery", 0}}, {{"lvxHostPortCmd", 65536}},
            {{"lvxHostPortPCL", 123.5}}, {{"receiveBufferBytes", -1}},
            {{"lvxHostPortPCL", fixture.m_imuPort}},
        };
        for (const auto &patch : invalid)
        {
            json errors;
            assert(!Access::offlineConfig(driver, patch, errors));
            assert(!errors.empty() && Access::values(driver) == before);
        }
        json errors;
        assert(!Access::config(
            driver, {{"lvxPortQuery", query.port() == 65535 ? 65534 : query.port() + 1}}, errors));
        assert(Access::values(driver) == before);

        // Fail after several sockets have opened; every earlier socket must be closed.
        UdpEndpoint occupied("127.0.0.1", fixture.m_pointPort);
        assert(driver.start());
        await(
            [&driver]
            {
                return !Access::transport(driver).at("error").get<string>().empty();
            });
        assert(driver.bRun());
        assert(Access::transport(driver).at("closed") == true);
        assert(query.empty());
        {
            UdpEndpoint releasedCommand("127.0.0.1", fixture.m_commandPort);
            UdpEndpoint releasedState("127.0.0.1", fixture.m_statePort);
        }
        // Leave the port occupied through another attempt, then recover without start().
        std::this_thread::sleep_for(std::chrono::milliseconds(1100));
        assert(Access::transport(driver).at("closed") == true);
        assert(Access::transport(driver).at("commandErrors") == 0);
        occupied.close();
        LIVOX2_CMD request;
        assert(hostCommand(query.receive().m_bytes, request));
        assert(request.m_cmdId == kLvx2CmdDiscover);
        assert(Access::transport(driver).at("error") == "");
        driver.stop();

        // Stopping during retry interrupts the delay and leaves the driver restartable.
        UdpEndpoint blockedAgain("127.0.0.1", fixture.m_pointPort);
        assert(driver.start());
        await(
            [&driver]
            {
                return !Access::transport(driver).at("error").get<string>().empty();
            });
        const auto stopping = std::chrono::steady_clock::now();
        driver.stop();
        assert(std::chrono::steady_clock::now() - stopping < std::chrono::milliseconds(500));
        assert(Access::transport(driver).at("closed") == true);
        blockedAgain.close();
        assert(driver.start());
        assert(hostCommand(query.receive().m_bytes, request));
        assert(request.m_cmdId == kLvx2CmdDiscover);
        driver.stop();
    }

    void testServiceTimers()
    {
        UdpEndpoint sensor("127.0.0.2");
        DriverFixture fixture(sensor.port());
        w_Livox2 &driver = fixture.m_driver;
        assert(Access::open(driver));
        Access::commandPort(driver, sensor.port());
        Access::connected(driver);
        Access::queue(driver, kKeyDetectMode, 1);
        const auto original = sensor.receive();
        LIVOX2_CMD command;
        assert(hostCommand(original.m_bytes, command));
        const uint64_t sent = Access::sent(driver);
        Access::timers(driver, sent);
        Access::service(driver, sent + 499 * kNsPerMs);
        assert(sensor.empty() && Access::pending(driver) == 1);
        for (int attempt = 1; attempt <= 2; ++attempt)
        {
            Access::service(driver, sent + attempt * 500 * kNsPerMs);
            assert(sensor.receive().m_bytes ==
                   original.m_bytes); // Retries retain sequence and payload.
            assert(Access::pending(driver) == 1 && !Access::failed(driver));
        }
        Access::service(driver, sent + 1500 * kNsPerMs);
        assert(sensor.empty() && Access::pending(driver) == 0 && Access::failed(driver));
        assert(Access::transport(driver).at("commandRetries") == 2);
        assert(Access::transport(driver).at("commandErrors") == 1);

        // Exercise discovery pacing without waiting for the wall clock.
        driver.stop();
        assert(Access::open(driver));
        const uint64_t now = getTns();
        Access::service(driver, now);
        assert(hostCommand(sensor.receive().m_bytes, command) &&
               command.m_cmdId == kLvx2CmdDiscover);
        const uint32_t sequence = command.m_seqNum;
        Access::service(driver, now + 500 * kNsPerMs);
        assert(sensor.empty());
        Access::service(driver, now + kNsPerSec);
        assert(hostCommand(sensor.receive().m_bytes, command) && command.m_seqNum != sequence);

        // A transport timeout clears the old clock epoch, pending commands and IMU history.
        json errors;
        assert(Access::config(driver, {{"tOutSec", 1}}, errors));
        Access::commandPort(driver, sensor.port());
        Access::connected(driver);
        Access::queue(driver, kKeyDetectMode, 0);
        sensor.receive();
        Access::points(driver, points(driver, 1, 10000000000ULL));
        Access::imu(driver, imuPacket(driver, 10000000000ULL));
        Access::timers(driver, now);
        Access::service(driver, now + kNsPerSec + 1);
        const auto reconnect = sensor.receive();
        assert(hostCommand(reconnect.m_bytes, command) && command.m_cmdId == kLvx2CmdDiscover);
        const auto reset = Access::transport(driver);
        assert(reset.at("state") == lvxState_deviceQuery && reset.at("pending") == 0);
        assert(!Access::failed(driver));
        std::deque<d_IMUStream::IMU_DATA> gyro;
        std::deque<d_IMUStream::IMU_DATA> acc;
        fixture.m_imu.get(gyro, acc);
        assert(gyro.empty() && acc.empty());
        vector<GEOMETRY_POINT> cloud;
        fixture.m_cloud.get(cloud, 0);
        assert(cloud.empty());

        sensor.send(wire(discoveryReply(command.m_seqNum, sensor.port())), reconnect.m_source);
        Access::receiveQuery(driver);
        assert(Access::transport(driver).at("state") == lvxState_init &&
               Access::pending(driver) == 6);
        for (int i = 0; i < 6; ++i)
        {
            assert(hostCommand(sensor.receive().m_bytes, command) &&
                   command.m_cmdId == kLvx2CmdSet);
        }
    }
}

int main()
{
    testProtocol();
    testCloud();
    testIMU();
    testIMUPreview();
    testIMUPreviewPersistence();
    testConfigPreservesLinkedStreams();
    testConfigurationAndACK();
    testOwnedSockets();
    testNetworkValidationAndBindFailure();
    testServiceTimers();
    std::cout
        << "Livox2 packet, cloud, IMU, control, localhost UDP and socket lifecycle tests passed\n";
}
#endif
