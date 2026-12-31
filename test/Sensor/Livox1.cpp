#ifdef OPENKAI_LIVOX1_TEST
#include "../../src/Sensor/LiDAR/Livox/Livox1/w_Livox1.h"

#include <cassert>
#include <chrono>
#include <iostream>
#include <poll.h>
#include <thread>

namespace kai
{
    struct Livox1TestAccess
    {
        static void outputs(w_Livox1 &driver, d_PCLStream &cloud, d_IMUStream &imu)
        {
            driver.m_pPCLout = &cloud;
            driver.m_pIMUout = &imu;
        }

        static void transform(w_Livox1 &driver, w_TransformRigid &transform)
        {
            driver.m_pTf = &transform;
        }

        static bool config(w_Livox1 &driver, const json &patch, json &errors, bool live = true)
        {
            return driver.applyConfig(patch, live, errors);
        }

        static json values(w_Livox1 &driver)
        {
            return driver.configValues();
        }

        static json schema(w_Livox1 &driver)
        {
            return driver.controlSchema();
        }

        static json preview(w_Livox1 &driver)
        {
            return driver.imuValues();
        }

        static void model(w_Livox1 &driver, uint8_t type = livox1::Avia)
        {
            driver.m_lvxDevType = type;
            driver.m_firmwareKnown = true;
            driver.m_firmware = {{11, 6, 0, 0}};
        }

        static void connected(w_Livox1 &driver)
        {
            driver.m_state = w_Livox1::State::Connected;
        }

        static bool open(w_Livox1 &driver)
        {
            string error;
            return driver.openSockets(error);
        }

        static void queue(w_Livox1 &driver, const string &key)
        {
            driver.setLvxValue(key);
        }

        static void ack(w_Livox1 &driver, const vector<uint8_t> &bytes)
        {
            assert(driver.recvLivoxCmd(bytes.data(), bytes.size()));
            driver.handleCtrlCmdAck(bytes.data(), bytes.size());
        }

        static void points(w_Livox1 &driver, const vector<uint8_t> &bytes)
        {
            assert(driver.recvLivoxData(bytes.data(), bytes.size()));
            driver.handlePointCloudData(bytes.data(), bytes.size());
        }

        static void imu(w_Livox1 &driver, const vector<uint8_t> &bytes)
        {
            assert(driver.recvLivoxData(bytes.data(), bytes.size()));
            driver.handleIMUData(bytes.data(), bytes.size());
        }

        static uint64_t timestamp(w_Livox1 &driver, const vector<uint8_t> &bytes)
        {
            return driver.dataTimestamp(bytes.data());
        }

        static void ppsElapsed(w_Livox1 &driver, uint64_t elapsed)
        {
            driver.m_ppsAnchorHost -= elapsed;
        }

        static void receiveBroadcast(w_Livox1 &driver)
        {
            driver.receive(w_Livox1::Broadcast);
        }

        static void receiveCommand(w_Livox1 &driver)
        {
            driver.receive(w_Livox1::Command);
        }

        static void receivePoints(w_Livox1 &driver)
        {
            driver.receive(w_Livox1::PointCloud);
        }

        static void receiveImu(w_Livox1 &driver)
        {
            driver.receive(w_Livox1::Imu);
        }

        static void service(w_Livox1 &driver, uint64_t now)
        {
            driver.service(now);
        }

        static void timers(w_Livox1 &driver, uint64_t now)
        {
            driver.m_lastRx = driver.m_lastHeartbeat = now;
        }

        static vector<vector<uint8_t>> pending(w_Livox1 &driver)
        {
            vector<vector<uint8_t>> result;
            for (const auto &entry : driver.m_pending)
            {
                result.push_back(entry.second.m_bytes);
            }
            return result;
        }

        static uint64_t sent(w_Livox1 &driver)
        {
            return driver.m_pending.begin()->second.m_sent;
        }

        static json transport(w_Livox1 &driver)
        {
            std::lock_guard<std::recursive_mutex> lock(driver.m_mutex);
            bool closed = true;
            for (int fd : driver.m_sockets)
            {
                closed &= fd < 0;
            }
            return {{"closed", closed},
                    {"connected", driver.m_state == w_Livox1::State::Connected},
                    {"error", driver.m_lastError},
                    {"initializing", driver.m_state == w_Livox1::State::Initializing},
                    {"discovering", driver.m_state == w_Livox1::State::Discovering},
                    {"failed", driver.m_configFailed},
                    {"pending", driver.m_pending.size()},
                    {"pointPackets", driver.m_pointPackets},
                    {"imuSamples", driver.m_imuSamples},
                    {"invalidPackets", driver.m_invalidPackets},
                    {"commandRetries", driver.m_commandRetries},
                    {"commandErrors", driver.m_commandErrors},
                    {"observed", driver.m_observed}};
        }
    };
}

namespace
{
    using namespace kai;
    using Access = Livox1TestAccess;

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

        void send(const vector<uint8_t> &bytes, uint16_t port)
        {
            sockaddr_in destination{};
            destination.sin_family = AF_INET;
            destination.sin_port = htons(port);
            destination.sin_addr.s_addr = inet_addr("127.0.0.1");
            send(bytes, destination);
        }

        Datagram receive()
        {
            pollfd descriptor{m_fd, POLLIN, 0};
            assert(::poll(&descriptor, 1, 2000) == 1 && (descriptor.revents & POLLIN));
            Datagram datagram;
            datagram.m_bytes.resize(65536);
            socklen_t size = sizeof(datagram.m_source);
            const ssize_t count =
                ::recvfrom(m_fd, datagram.m_bytes.data(), datagram.m_bytes.size(), 0,
                           reinterpret_cast<sockaddr *>(&datagram.m_source), &size);
            assert(count >= 0);
            datagram.m_bytes.resize(static_cast<size_t>(count));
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
        explicit DriverFixture(uint16_t sensorPort)
        {
            UdpEndpoint broadcast;
            UdpEndpoint command;
            UdpEndpoint point;
            UdpEndpoint inertial;
            m_broadcastPort = broadcast.port();
            m_commandPort = command.port();
            m_pointPort = point.port();
            m_imuPort = inertial.port();
            m_config.setJson({{"name", "livox1-local-test"},
                              {"class", "w_Livox1"},
                              {"lvxIP", "127.0.0.2"},
                              {"lvxHostIP", "127.0.0.1"},
                              {"lvxPortBroadcast", m_broadcastPort},
                              {"lvxPortCmd", sensorPort},
                              {"lvxHostPortCmd", m_commandPort},
                              {"lvxHostPortPCL", m_pointPort},
                              {"lvxHostPortIMU", m_imuPort}});
            m_driver.Base::setConfig(&m_config, m_config.getJson());
            assert(m_driver.loadConfig());
            Access::outputs(m_driver, m_cloud, m_imu);
        }

        JsonCfg m_config;
        d_PCLStream m_cloud;
        d_IMUStream m_imu;
        w_Livox1 m_driver;
        uint16_t m_broadcastPort;
        uint16_t m_commandPort;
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

    vector<uint8_t> reply(const vector<uint8_t> &request, const vector<uint8_t> &payload = {0})
    {
        assert(livox1::validCommand(request.data(), request.size()));
        return livox1::makeCommand(request[9], request[10], 1, livox1::u16(request.data() + 5),
                                   payload);
    }

    void put(vector<uint8_t> &bytes, size_t offset, uint64_t value, size_t size)
    {
        for (size_t i = 0; i < size; ++i)
        {
            bytes.at(offset + i) = static_cast<uint8_t>(value >> (8 * i));
        }
    }

    vector<uint8_t> packet(uint8_t type, uint64_t stamp = 1000000000ULL)
    {
        // Packet dimensions come from section 3.3 of Livox's legacy protocol,
        // independently of the implementation's pointSize/pointCount helpers.
        constexpr size_t kSizes[] = {13, 9, 14, 10, 28, 16, 24, 42, 22};
        constexpr size_t kCounts[] = {100, 100, 96, 96, 48, 48, 1, 30, 30};
        assert(type < 9);
        vector<uint8_t> bytes(18 + kSizes[type] * kCounts[type]);
        bytes[0] = 5;
        bytes[1] = bytes[2] = 1;
        bytes[9] = type;
        put(bytes, 10, stamp, 8);
        return bytes;
    }

    void testCommandGoldenVectors()
    {
        // CRC32 golden values independently calculated using zlib.crc32(data,
        // 0x564f580a), matching the seed inversion in Livox SDK FastCRCsw.cpp.
        const vector<uint8_t> handshake{
            0xaa, 0x01, 0x19, 0x00, 0x00, 0x34, 0x12, 0x8d, 0xba, 0x00, 0x01,
            0xc0, 0xa8, 0x01, 0x32, 0xc0, 0xda, 0xc1, 0xda, 0xc2, 0xda,
            0x59, 0x4a, 0xa2, 0xe6};
        const vector<uint8_t> heartbeat{
            0xaa, 0x01, 0x0f, 0x00, 0x00, 0x01, 0x00, 0xdc, 0xce, 0x00, 0x03,
            0x14, 0x60, 0xc6, 0x37};
        const vector<uint8_t> tripleReturn{
            0xaa, 0x01, 0x10, 0x00, 0x00, 0x02, 0x00, 0x08, 0x3a, 0x01, 0x06,
            0x03, 0xc9, 0xaa, 0x6f, 0xbf};
        assert(livox1::makeCommand(0, 1, 0, 0x1234,
                   {192, 168, 1, 50, 0xc0, 0xda, 0xc1, 0xda, 0xc2, 0xda}) == handshake);
        assert(livox1::makeCommand(0, 3, 0, 1) == heartbeat);
        assert(livox1::makeCommand(1, 6, 0, 2, {3}) == tripleReturn);
        constexpr uint8_t kDigits[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
        assert(livox1::crc32(kDigits, sizeof(kDigits)) == 0xb08db5b1U);
        for (const auto &bytes : {handshake, heartbeat, tripleReturn})
        {
            assert(livox1::validCommand(bytes.data(), bytes.size()));
            for (size_t n = 0; n < bytes.size(); ++n)
            {
                assert(!livox1::validCommand(bytes.data(), n));
            }
            for (size_t i = 0; i < bytes.size(); ++i)
            {
                auto corrupt = bytes;
                corrupt[i] ^= 1;
                assert(!livox1::validCommand(corrupt.data(), corrupt.size()));
            }
            auto trailing = bytes;
            trailing.push_back(0);
            assert(!livox1::validCommand(trailing.data(), trailing.size()));
        }
        assert(!livox1::validCommand(nullptr, 15));
        const auto largest = livox1::makeCommand(0, 11, 0, 1, vector<uint8_t>(1385));
        assert(largest.size() == 1400 && livox1::validCommand(largest.data(), largest.size()));
        bool bounded = false;
        try
        {
            livox1::makeCommand(0, 11, 0, 1, vector<uint8_t>(1386));
        }
        catch (const std::length_error &)
        {
            bounded = true;
        }
        assert(bounded);
    }

    void testDataPacketsAndTimestamps()
    {
        for (uint8_t type = 0; type < 9; ++type)
        {
            auto bytes = packet(type);
            assert(livox1::validData(bytes.data(), bytes.size()));
            for (size_t n = 0; n < bytes.size(); ++n)
            {
                assert(!livox1::validData(bytes.data(), n));
            }
            auto trailing = bytes;
            trailing.push_back(0);
            assert(!livox1::validData(trailing.data(), trailing.size()));
            bytes[0] = 4;
            assert(!livox1::validData(bytes.data(), bytes.size()));
            bytes[0] = 5;
            bytes[9] = 9;
            assert(!livox1::validData(bytes.data(), bytes.size()));
        }
        assert(!livox1::validData(nullptr, 18));
        uint64_t stamp = 0;
        vector<uint8_t> utc{24, 2, 29, 12, 0, 0, 0, 0};
        put(utc, 4, 1234567, 4);
        assert(livox1::timestamp(utc.data(), 3, stamp));
        assert(stamp == 1709208001234567000ULL); // 2024-02-29T12:00:01.234567Z
        utc[0] = 23;
        assert(!livox1::timestamp(utc.data(), 3, stamp));
        utc[0] = 24;
        utc[1] = 13;
        assert(!livox1::timestamp(utc.data(), 3, stamp));
        utc[1] = 2;
        utc[3] = 24;
        assert(!livox1::timestamp(utc.data(), 3, stamp));
        utc[3] = 12;
        put(utc, 4, 3600000000ULL, 4);
        assert(!livox1::timestamp(utc.data(), 3, stamp));
        vector<uint8_t> raw(8);
        put(raw, 0, 123456789, 8);
        for (uint8_t type : {0, 1})
        {
            assert(livox1::timestamp(raw.data(), type, stamp) && stamp == 123456789);
        }
        // PPS timestamps are shifted by one second, leaving room for the
        // documented negative IMU compensation near a PPS rising edge.
        assert(livox1::timestamp(raw.data(), 4, stamp) && stamp == 1123456789);
        put(raw, 0, static_cast<uint64_t>(-1000000LL), 8);
        assert(livox1::timestamp(raw.data(), 4, stamp) && stamp == 999000000);
        put(raw, 0, 1000000000, 8);
        assert(livox1::timestamp(raw.data(), 4, stamp) && stamp == 2000000000);
        put(raw, 0, 1200000000, 8);
        assert(livox1::timestamp(raw.data(), 4, stamp) && stamp == 2200000000);
        put(raw, 0, static_cast<uint64_t>(INT64_MAX), 8);
        assert(livox1::timestamp(raw.data(), 4, stamp));
        assert(stamp == static_cast<uint64_t>(INT64_MAX) + 1000000000ULL);
        for (int64_t offset : {INT64_MIN, static_cast<int64_t>(-1000000000)})
        {
            put(raw, 0, static_cast<uint64_t>(offset), 8);
            assert(!livox1::timestamp(raw.data(), 4, stamp));
        }
        put(raw, 0, static_cast<uint64_t>(-999999999LL), 8);
        assert(livox1::timestamp(raw.data(), 4, stamp) && stamp == 1);
        assert(!livox1::timestamp(raw.data(), 2, stamp));
        assert(!livox1::timestamp(raw.data(), 5, stamp));
    }

    void testPointLayoutsAndTiming()
    {
        for (uint8_t type : {0, 2, 4, 7})
        {
            auto bytes = packet(type);
            size_t echoes = 1;
            if (type == 4)
            {
                echoes = 2;
            }
            else if (type == 7)
            {
                echoes = 3;
            }
            for (size_t echo = 0; echo < echoes; ++echo)
            {
                const size_t offset = 18 + 14 * echo;
                put(bytes, offset, 1000 * (echo + 1), 4);
                put(bytes, offset + 4, static_cast<uint32_t>(-2000), 4);
                put(bytes, offset + 8, 3000, 4);
                bytes[offset + 12] = static_cast<uint8_t>(200 + echo);
                if (type != 0)
                {
                    bytes[offset + 13] = static_cast<uint8_t>(0x10 * echo);
                }
                livox1::Point point;
                assert(livox1::decodePoint(bytes.data() + 18, type, echo, point));
                assert(std::abs(point.m_x - (echo + 1)) < 1e-5f);
                assert(std::abs(point.m_y + 2) < 1e-5f && std::abs(point.m_z - 3) < 1e-5f);
                assert(point.m_reflectivity == 200 + echo);
                assert(point.m_tag == (type == 0 ? 0 : 0x10 * echo));
            }
            livox1::Point point;
            assert(!livox1::decodePoint(bytes.data() + 18, type, echoes, point));
        }
        for (uint8_t type : {1, 3, 5, 8})
        {
            auto bytes = packet(type);
            const bool multiple = type == 5 || type == 8;
            size_t echoes = 1;
            if (type == 5)
            {
                echoes = 2;
            }
            else if (type == 8)
            {
                echoes = 3;
            }
            put(bytes, 18 + (multiple ? 0 : 4), 9000, 2);
            put(bytes, 18 + (multiple ? 2 : 6), 9000, 2);
            for (size_t echo = 0; echo < echoes; ++echo)
            {
                const size_t offset = 18 + (multiple ? 4 + 6 * echo : 0);
                put(bytes, offset, 1000 * (echo + 1), 4);
                bytes[multiple ? offset + 4 : 26] = static_cast<uint8_t>(100 + echo);
                if (type != 1)
                {
                    bytes[multiple ? offset + 5 : 27] = static_cast<uint8_t>(0x10 * echo);
                }
                livox1::Point point;
                assert(livox1::decodePoint(bytes.data() + 18, type, echo, point));
                assert(std::abs(point.m_x) < 1e-5f && std::abs(point.m_z) < 1e-5f);
                assert(std::abs(point.m_y - (echo + 1)) < 1e-5f);
                assert(point.m_reflectivity == 100 + echo);
                assert(point.m_tag == (type == 1 ? 0 : 0x10 * echo));
            }
            put(bytes, 18 + (multiple ? 0 : 4), 18001, 2);
            livox1::Point point;
            assert(!livox1::decodePoint(bytes.data() + 18, type, 0, point));
        }
        for (uint8_t device : {1, 6})
        {
            assert(livox1::pointTime(100, device, 2, 95) == 950100);
        }
        for (uint8_t device : {2, 3, 7})
        {
            assert(livox1::pointTime(100, device, 2, 6) == 25100);
            assert(livox1::pointTime(100, device, 2, 95) == 395933);
            for (uint8_t type : {4, 5})
            {
                assert(livox1::pointTime(100, device, type, 0) == 100);
                assert(livox1::pointTime(100, device, type, 1) == 100);
                assert(livox1::pointTime(100, device, type, 2) == 4266);
                assert(livox1::pointTime(100, device, type, 95) == 195933);
            }
        }
        for (uint8_t type : {7, 8})
        {
            assert(livox1::pointTime(100, 7, type, 2) == 100);
            assert(livox1::pointTime(100, 7, type, 3) == 4266);
            assert(livox1::pointTime(100, 7, type, 89) == 120933);
        }
    }

    vector<uint8_t> singlePoint(uint64_t stamp)
    {
        auto bytes = packet(2, stamp);
        put(bytes, 18, 1000, 4);
        bytes[30] = 255;
        return bytes;
    }

    vector<uint8_t> imuPacket(uint64_t stamp)
    {
        auto bytes = packet(6, stamp);
        constexpr float kValues[] = {0.1f, -0.2f, 0.3f, 0.0f, 0.0f, 1.0f};
        for (size_t i = 0; i < 6; ++i)
        {
            uint32_t value;
            memcpy(&value, kValues + i, sizeof(value));
            put(bytes, 18 + 4 * i, value, 4);
        }
        return bytes;
    }

    void testOutputAdapters()
    {
        d_PCLStream cloud;
        d_IMUStream imu;
        w_Livox1 driver;
        w_TransformRigid transform;
        Access::outputs(driver, cloud, imu);
        Access::model(driver);
        Access::connected(driver);
        transform.setTranslation(5, -3, 2);
        Access::transform(driver, transform);
        constexpr uint64_t kStampNs = 10000000000ULL;
        vector<GEOMETRY_POINT> actual;
        const uint64_t before = getTns();
        Access::points(driver, singlePoint(kStampNs));
        assert(cloud.get(actual, 0) >= before &&
               actual.size() == 1); // first packet is published immediately
        assert(cloud.get(actual, 0) != kStampNs); // stream freshness uses the host clock
        assert(actual[0].m_tStamp == kStampNs);
        assert((actual[0].m_vP - Vector3f(6, -3, 2)).norm() < 1e-5f);
        assert(actual[0].m_vC.isApprox(Vector3f::Ones()));
        cloud.clear(3); // retained capacity belongs to the shared output stream
        Access::points(driver, singlePoint(kStampNs));
        Access::points(driver, singlePoint(kStampNs)); // duplicate timestamps remain available
        Access::points(driver, singlePoint(kStampNs - 100)); // reordered packets remain available
        cloud.get(actual, 0);
        assert(actual.size() == 3 && actual[0].m_tStamp == kStampNs &&
               actual[1].m_tStamp == kStampNs);
        assert(actual[2].m_tStamp == kStampNs - 100);
        Access::points(driver, singlePoint(kStampNs + 100000000));
        cloud.get(actual, 0);
        assert(actual.size() == 3 && actual[0].m_tStamp == kStampNs &&
               actual[1].m_tStamp == kStampNs - 100);
        assert(actual[2].m_tStamp == kStampNs + 100000000);
        cloud.get(actual, kStampNs);
        assert(actual.size() == 1 && actual[0].m_tStamp == kStampNs + 100000000);
        const auto invalidBefore = Access::transport(driver).at("invalidPackets");
        Access::points(
            driver,
            singlePoint(0)); // a zero timestamp still reaches the ring and evicts the oldest point
        cloud.get(actual, 0);
        assert(actual.size() == 2 && actual[0].m_tStamp == kStampNs - 100);
        assert(actual[1].m_tStamp == kStampNs + 100000000);
        assert(Access::transport(driver).at("pointPackets") == 6);
        assert(Access::transport(driver).at("invalidPackets") == invalidBefore);
        Access::imu(driver, imuPacket(kStampNs));
        Access::imu(driver, imuPacket(kStampNs));
        std::deque<d_IMUStream::IMU_DATA> gyro;
        std::deque<d_IMUStream::IMU_DATA> acc;
        imu.get(gyro, acc);
        assert(gyro.size() == 1 && acc.size() == 1);
        assert(gyro[0].m_tCaptureNs == kStampNs && acc[0].m_tCaptureNs == kStampNs);
        assert(std::abs(gyro[0].m_value.y() + 0.2f) < 1e-5f);
        assert(std::abs(acc[0].m_value.z() - 9.80665f) < 1e-5f);
        assert(!Access::preview(driver).at("previewEnabled").get<bool>());
        for (unsigned i = 0; i < 3; ++i)
        {
            Access::preview(driver);
        }
        imu.get(gyro, acc);
        assert(gyro.size() == 1); // UI preview never consumes SLAM data
        json errors;
        assert(Access::config(driver, {{"bIMUPreview", true}}, errors));
        Access::imu(driver, imuPacket(kStampNs + 5000000));
        Access::imu(driver, imuPacket(kStampNs + 10000000));
        assert(Access::preview(driver).at("available") == true);
        assert(Access::preview(driver).at("orientationValid") == true);
        imu.get(gyro, acc);
        assert(gyro.size() == 3);
        assert(Access::config(driver, {{"lvxIMUDataEn", 0}}, errors));
        imu.get(gyro, acc);
        assert(gyro.empty() && acc.empty());
        driver.clear();
        cloud.get(actual, 0);
        assert(actual.empty());
    }

    void testAtomicConfiguration()
    {
        UdpEndpoint sensor("127.0.0.2");
        DriverFixture fixture(sensor.port());
        auto &driver = fixture.m_driver;
        Access::model(driver);
        const auto before = Access::values(driver);
        json errors;
        const json invalid[] = {{{"lvxReturnMode", 4}, {"bReflectivity", false}},
            {{"lvxCoordinate", 2}}, {{"lvxScanPattern", -1}}, {{"lvxWorkMode", 0}},
            {{"lvxIP", "239.1.2.3"}}, {{"lvxHostIP", "not-an-ip"}},
            {{"lvxHostPortPCL", fixture.m_imuPort}}, {{"lvxPortCmd", 0}},
            {{"lvxHostPortIMU", 65536}},
            {{"receiveBufferBytes", -1}},
            {{"vRangeD", {10, 1}}},
            {{"vColorDefault", {1, "bad", 1}}},
            {{"bIMUPreview", 1}}, {{"bIMUStab", true}, {"bReflectivity", false}}
        };
        for (const auto &patch : invalid)
        {
            assert(!Access::config(driver, patch, errors, false));
            assert(!errors.empty() && Access::values(driver) == before);
        }
        assert(!Access::config(driver, {{"lvxHostIP", "127.0.0.3"}}, errors));
        assert(Access::values(driver) == before);
        assert(Access::config(driver, {{"lvxReturnMode", 3}, {"lvxScanPattern", 1},
                                       {"bReflectivity", false}, {"bIMUPreview", true}}, errors));
        assert(Access::values(driver).at("lvxReturnMode") == 3);
        assert(driver.saveConfig(false));
        w_Livox1 restored;
        restored.Base::setConfig(&fixture.m_config, fixture.m_config.getJson());
        assert(restored.loadConfig());
        assert(Access::values(restored).at("lvxReturnMode") == 3);
        assert(Access::values(restored).at("bIMUPreview") == true);
    }

    void testPersistentParameters()
    {
        UdpEndpoint sensor("127.0.0.2");
        DriverFixture fixture(sensor.port());
        auto &driver = fixture.m_driver;
        Access::model(driver);
        assert(Access::schema(driver).at("lvxHighSensitivity").at("supported") == true);
        const auto before = Access::values(driver);
        json errors;
        assert(!Access::config(driver, {{"lvxHighSensitivity", 1}, {"lvxScanPattern", 1}}, errors));
        assert(Access::values(driver) == before);
        assert(
            Access::config(driver, {{"lvxHighSensitivity", false}, {"lvxScanPattern", 1}}, errors));
        assert(Access::open(driver));
        for (const auto &entry :
             vector<std::pair<string, uint8_t>>{{"lvxHighSensitivity", 1}, {"lvxScanPattern", 2}})
        {
            Access::queue(driver, entry.first);
            const auto command = sensor.receive().m_bytes;
            assert(command[9] == 0 && command[10] == 11 && command.size() == 20);
            assert(livox1::u16(command.data() + 11) == entry.second);
            assert(livox1::u16(command.data() + 13) == 1);
            assert(command[15] == (entry.second == 2 ? 1 : 0));
            Access::ack(driver, reply(command, {0}));
            assert(Access::pending(driver).size() ==
                   1); // parameter ACKs include key and error fields
            Access::ack(driver, reply(command, {0, 0, 0, 0}));
            assert(Access::pending(driver).empty());
        }
        assert(Access::transport(driver).at("observed").at("lvxHighSensitivity") == false);
        assert(Access::transport(driver).at("observed").at("lvxScanPattern") == 1);
        Access::model(driver, livox1::Horizon);
        assert(Access::schema(driver).at("lvxHighSensitivity").at("supported") == false);
        assert(Access::schema(driver).at("lvxScanPattern").at("supported") == false);
        assert(!Access::config(driver, {{"lvxHighSensitivity", true}}, errors));
    }

    void testSharedPpsClock()
    {
        w_Livox1 driver;
        auto point = singlePoint(999000000);
        point[8] = 4;
        assert(Access::timestamp(driver, point) == 1999000000);
        put(point, 10, 1000000, 8);
        assert(Access::timestamp(driver, point) == 2001000000); // PPS edge
        auto inertial = imuPacket(static_cast<uint64_t>(-1000000LL));
        inertial[8] = 4;
        assert(Access::timestamp(driver, inertial) ==
               1999000000); // compensated IMU from before the edge
        put(inertial, 10, 2000000, 8);
        assert(Access::timestamp(driver, inertial) == 2002000000);
        Access::ppsElapsed(driver, 3 * kNsPerSec);
        assert(Access::timestamp(driver, point) == 5001000000); // idle spans multiple PPS periods
    }

    void testPpsLossAndArithmeticLimits()
    {
        w_Livox1 driver;
        auto point = singlePoint(1200000000);
        point[8] = 4;
        assert(livox1::validData(point.data(), point.size()));
        assert(Access::timestamp(driver, point) == 2200000000);
        // During PPS loss the device offset keeps increasing instead of wrapping.
        Access::ppsElapsed(driver, kNsPerSec);
        put(point, 10, 2200000000, 8);
        assert(livox1::validData(point.data(), point.size()));
        assert(Access::timestamp(driver, point) == 3200000000);
        auto inertial = imuPacket(2199000000);
        inertial[8] = 4;
        assert(Access::timestamp(driver, inertial) == 3199000000);

        w_Livox1 extreme;
        put(point, 10, static_cast<uint64_t>(INT64_MAX), 8);
        assert(livox1::validData(point.data(), point.size()));
        assert(Access::timestamp(extreme, point) == static_cast<uint64_t>(INT64_MAX) + kNsPerSec);
        // This difference exceeded int64 in the former signed subtraction.
        put(inertial, 10, static_cast<uint64_t>(-999999999LL), 8);
        const auto reconstructed = Access::timestamp(extreme, inertial);
        assert(reconstructed > static_cast<uint64_t>(INT64_MAX));
        assert(reconstructed < static_cast<uint64_t>(INT64_MAX) + 2 * kNsPerSec);
        put(inertial, 10, static_cast<uint64_t>(INT64_MIN), 8);
        assert(!livox1::validData(inertial.data(), inertial.size()));
        assert(Access::timestamp(extreme, inertial) == 0);

        // Force an elapsed duration that would exceed the unsigned output clock.
        // The shared-clock mapper must reject it before conversion to uint64.
        Access::ppsElapsed(extreme, UINT64_MAX / 2 + 20 * kNsPerSec);
        assert(Access::timestamp(extreme, point) == 0);

        w_Livox1 beforeEpoch;
        put(inertial, 10, static_cast<uint64_t>(-999999999LL), 8);
        assert(Access::timestamp(beforeEpoch, inertial) == 1);
        put(point, 10, 0, 8);
        assert(Access::timestamp(beforeEpoch, point) == 0); // inferred timestamp before the epoch
    }

    void testAcknowledgementsAndRetries()
    {
        UdpEndpoint sensor("127.0.0.2");
        DriverFixture fixture(sensor.port());
        auto &driver = fixture.m_driver;
        assert(Access::open(driver));
        Access::model(driver);
        Access::connected(driver);
        Access::queue(driver, "lvxReturnMode");
        const auto first = sensor.receive().m_bytes;
        assert(first[9] == 1 && first[10] == 6 && first[11] == 0);
        const uint16_t sequence = livox1::u16(first.data() + 5);
        Access::ack(driver, livox1::makeCommand(1, 6, 1, sequence - 1, {0}));
        Access::ack(driver, livox1::makeCommand(1, 8, 1, sequence, {0}));
        Access::ack(driver, reply(first, {}));
        assert(Access::pending(driver).size() == 1); // stale, wrong-command and short ACKs ignored
        Access::ack(driver, reply(first, {1}));
        assert(Access::pending(driver).empty() && Access::transport(driver).at("failed") == true);

        Access::queue(driver, "lvxCoordinate");
        const auto command = sensor.receive().m_bytes;
        const auto sent = Access::sent(driver);
        Access::timers(driver, sent + 499 * kNsPerMs);
        Access::service(driver, sent + 499 * kNsPerMs);
        assert(sensor.empty());
        for (unsigned attempt = 1; attempt <= 2; ++attempt)
        {
            const auto now = sent + attempt * 500 * kNsPerMs;
            Access::timers(driver, now);
            Access::service(driver, now);
            assert(sensor.receive().m_bytes == command); // retry preserves payload and sequence
        }
        Access::timers(driver, sent + 1500 * kNsPerMs);
        Access::service(driver, sent + 1500 * kNsPerMs);
        assert(sensor.empty() && Access::pending(driver).empty());
        assert(Access::transport(driver).at("commandRetries") == 2);
        assert(Access::transport(driver).at("commandErrors") == 2);
        driver.stop();
    }

    vector<uint8_t> broadcast(uint8_t model = livox1::Avia)
    {
        vector<uint8_t> payload(19);
        memcpy(payload.data(), "LOCAL-AVIA-001", 14);
        payload[16] = model;
        return livox1::makeCommand(0, 0, 2, 1, payload);
    }

    void testLocalhostLifecycle()
    {
        UdpEndpoint sensor("127.0.0.2");
        UdpEndpoint other("127.0.0.3");
        DriverFixture fixture(sensor.port());
        auto &driver = fixture.m_driver;
        assert(Access::open(driver));
        other.send(broadcast(), fixture.m_broadcastPort);
        Access::receiveBroadcast(driver);
        assert(sensor.empty());
        auto badBroadcast = broadcast();
        badBroadcast.back() ^= 1;
        sensor.send(badBroadcast, fixture.m_broadcastPort);
        Access::receiveBroadcast(driver);
        assert(sensor.empty());
        sensor.send(broadcast(), fixture.m_broadcastPort);
        Access::receiveBroadcast(driver);
        const auto handshake = sensor.receive();
        assert(livox1::validCommand(handshake.m_bytes.data(), handshake.m_bytes.size()));
        assert(handshake.m_bytes[4] == 1 && handshake.m_bytes[9] == 0 &&
               handshake.m_bytes[10] == 1);
        assert(handshake.m_bytes.size() == 25);
        assert(livox1::u32(handshake.m_bytes.data() + 11) == inet_addr("127.0.0.1"));
        assert(livox1::u16(handshake.m_bytes.data() + 15) == fixture.m_pointPort);
        assert(livox1::u16(handshake.m_bytes.data() + 17) == fixture.m_commandPort);
        assert(livox1::u16(handshake.m_bytes.data() + 19) == fixture.m_imuPort);
        assert(ntohs(handshake.m_source.sin_port) == fixture.m_commandPort);
        sensor.send(reply(handshake.m_bytes), handshake.m_source);
        Access::receiveCommand(driver);
        for (unsigned i = 0; i < 2; ++i)
        {
            const auto request = sensor.receive();
            assert(request.m_bytes[9] == 0 &&
                   (request.m_bytes[10] == 2 || request.m_bytes[10] == 3));
            sensor.send(reply(request.m_bytes, request.m_bytes[10] == 2
                                                   ? vector<uint8_t>{0, 11, 6, 0, 0}
                                                   : vector<uint8_t>{0, 0, 0, 0, 0, 0, 0}),
                request.m_source);
            Access::receiveCommand(driver);
        }
        assert(Access::transport(driver).at("initializing") == true);
        assert(Access::pending(driver).empty() && sensor.empty());
        // A still-initializing device must receive heartbeat, never an early sampling request.
        Access::service(driver, getTns() + kNsPerSec);
        const auto heartbeat = sensor.receive();
        assert(heartbeat.m_bytes[9] == 0 && heartbeat.m_bytes[10] == 3);
        sensor.send(reply(heartbeat.m_bytes, {0, 5, 0, 0, 0, 0, 0}), heartbeat.m_source);
        Access::receiveCommand(driver);
        assert(Access::pending(driver).size() == 1 &&
               Access::transport(driver).at("initializing") == true);
        sensor.send(reply(heartbeat.m_bytes, {0, 1, 0, 0, 0, 0, 0}), heartbeat.m_source);
        Access::receiveCommand(driver);
        unsigned configs = 0;
        unsigned sampling = 0;
        while (!sensor.empty())
        {
            const auto request = sensor.receive();
            const auto &bytes = request.m_bytes;
            vector<uint8_t> response{0};
            if (bytes[9] == 0 && bytes[10] == 4)
            {
                assert(configs == 5 && bytes[11] == 1);
                ++sampling;
            }
            else
            {
                ++configs;
                if (bytes[9] == 1 && bytes[10] == 7)
                {
                    response = {0, 0};
                }
                else if (bytes[9] == 1 && bytes[10] == 9)
                {
                    response = {0, 1};
                }
                else if (bytes[9] == 0 && bytes[10] == 12)
                {
                    assert(bytes.size() == 18 && bytes[11] == 1 && bytes[13] == 0);
                    const uint8_t key = bytes[12];
                    assert(key == 1 || key == 2);
                    response = {0, 0, 0, 0, key, 0, 1, 0, static_cast<uint8_t>(key == 1)};
                }
                else
                {
                    assert(bytes[9] == 0 && bytes[10] == 5); // Avia has no fan
                }
            }
            sensor.send(reply(bytes, response), request.m_source);
            Access::receiveCommand(driver);
            assert(configs <= 5 && sampling <= 1);
        }
        assert(sampling == 1 && Access::transport(driver).at("connected") == true);
        assert(Access::transport(driver).at("failed") == false);

        constexpr uint64_t kStampNs = 10000000000ULL;
        other.send(singlePoint(kStampNs), fixture.m_pointPort);
        sensor.send(imuPacket(kStampNs), fixture.m_pointPort);
        sensor.send({1, 2, 3}, fixture.m_pointPort);
        auto oversized = singlePoint(kStampNs);
        oversized.resize(8192);
        sensor.send(oversized, fixture.m_pointPort); // MSG_TRUNC must reject a valid prefix
        sensor.send(singlePoint(kStampNs), fixture.m_pointPort);
        sensor.send(singlePoint(kStampNs + 100000000), fixture.m_pointPort);
        Access::receivePoints(driver);
        assert(Access::transport(driver).at("pointPackets") == 2);
        vector<GEOMETRY_POINT> points;
        assert(fixture.m_cloud.get(points, 0) > 0 && points.size() == 2);
        assert(points[0].m_tStamp == kStampNs && points[1].m_tStamp == kStampNs + 100000000);
        assert(points[0].m_vP.isApprox(Vector3f(1, 0, 0)));
        other.send(imuPacket(kStampNs), fixture.m_imuPort);
        sensor.send(singlePoint(kStampNs), fixture.m_imuPort);
        sensor.send(imuPacket(kStampNs), fixture.m_imuPort);
        Access::receiveImu(driver);
        assert(Access::transport(driver).at("imuSamples") == 1);
        assert(Access::transport(driver).at("invalidPackets").get<unsigned>() >= 5);

        // Loss of the control connection discards the old sensor clock epoch.
        json errors;
        assert(Access::config(driver, {{"tOutSec", 2}}, errors));
        const auto now = getTns();
        Access::timers(driver, now);
        Access::service(driver, now + 2 * kNsPerSec + 1);
        assert(Access::transport(driver).at("discovering") == true);
        assert(Access::pending(driver).empty());
        std::deque<d_IMUStream::IMU_DATA> gyro;
        std::deque<d_IMUStream::IMU_DATA> acc;
        fixture.m_imu.get(gyro, acc);
        assert(gyro.empty() && acc.empty());
        fixture.m_cloud.get(points, 0);
        assert(points.empty());
        sensor.send(broadcast(), fixture.m_broadcastPort);
        Access::receiveBroadcast(driver);
        const auto newHandshake = sensor.receive();
        assert(newHandshake.m_bytes[10] == 1);
        assert(livox1::u16(newHandshake.m_bytes.data() + 5) !=
               livox1::u16(handshake.m_bytes.data() + 5));
        driver.stop();
        driver.stop();
        assert(Access::transport(driver).at("closed") == true && Access::pending(driver).empty());
        UdpEndpoint releasedCommand("127.0.0.1", fixture.m_commandPort);
        UdpEndpoint releasedPoint("127.0.0.1", fixture.m_pointPort);
        UdpEndpoint releasedImu("127.0.0.1", fixture.m_imuPort);
    }

    void testBindFailureAndWorkerShutdown()
    {
        UdpEndpoint sensor("127.0.0.2");
        DriverFixture fixture(sensor.port());
        auto &driver = fixture.m_driver;
        UdpEndpoint occupied("127.0.0.1", fixture.m_pointPort);
        assert(driver.start());
        await(
            [&driver]
            {
                return !Access::transport(driver).at("error").get<string>().empty();
            });
        assert(driver.bRun());
        assert(Access::transport(driver).at("closed") == true);
        {
            UdpEndpoint releasedCommand("127.0.0.1", fixture.m_commandPort);
        }
        // Repeated failures remain recoverable and do not send protocol traffic.
        std::this_thread::sleep_for(std::chrono::milliseconds(1100));
        assert(Access::transport(driver).at("closed") == true);
        assert(Access::transport(driver).at("commandErrors") == 0);
        occupied.close();
        await(
            [&driver]
            {
                return !Access::transport(driver).at("closed").get<bool>();
            });
        assert(Access::transport(driver).at("error") == "");
        sensor.send(broadcast(), fixture.m_broadcastPort);
        const auto handshake = sensor.receive();
        assert(handshake.m_bytes[9] == 0 && handshake.m_bytes[10] == 1);
        driver.stop();
        assert(Access::transport(driver).at("closed") == true);
        assert(driver.start()); // starting the worker again does not reuse pending requests
        await(
            [&driver]
            {
                return !Access::transport(driver).at("closed").get<bool>();
            });
        sensor.send(broadcast(), fixture.m_broadcastPort);
        const auto restarted = sensor.receive();
        assert(restarted.m_bytes[9] == 0 && restarted.m_bytes[10] == 1);
        assert(livox1::u16(restarted.m_bytes.data() + 5) !=
               livox1::u16(handshake.m_bytes.data() + 5));
        driver.stop();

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
        await(
            [&driver]
            {
                return !Access::transport(driver).at("closed").get<bool>();
            });
        sensor.send(broadcast(), fixture.m_broadcastPort);
        assert(sensor.receive().m_bytes[10] == 1);
        driver.stop();
    }
}

int main()
{
    testCommandGoldenVectors();
    testDataPacketsAndTimestamps();
    testPointLayoutsAndTiming();
    testOutputAdapters();
    testAtomicConfiguration();
    testPersistentParameters();
    testSharedPpsClock();
    testPpsLossAndArithmeticLimits();
    testAcknowledgementsAndRetries();
    testLocalhostLifecycle();
    testBindFailureAndWorkerShutdown();
    std::cout << "Livox1 protocol and driver regression tests passed\n";
}
#endif
