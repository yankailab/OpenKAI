#include "../../src/Sensor/LiDAR/RoboSense/Airy/AiryProtocol.h"

#include <cassert>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>

namespace
{
    using namespace kai::airy;

    void put(std::vector<uint8_t> &bytes, size_t offset, uint64_t value, size_t size)
    {
        for (size_t i = 0; i < size; ++i)
        {
            bytes[offset + size - 1 - i] = static_cast<uint8_t>(value >> (8 * i));
        }
    }

    void floatAt(std::vector<uint8_t> &bytes, size_t offset, float value)
    {
        uint32_t bits;
        std::memcpy(&bits, &value, 4);
        put(bytes, offset, bits, 4);
    }

    std::vector<uint8_t> difop()
    {
        std::vector<uint8_t> bytes(1248, 0);
        constexpr uint8_t kMagic[] = {0xa5, 0xff, 0, 0x5a, 0x11, 0x11, 0x55, 0x55};
        std::memcpy(bytes.data(), kMagic, 8);
        put(bytes, 8, 600, 2);
        put(bytes, 10, 0xc0a801c8, 4);
        put(bytes, 14, 0xc0a80166, 4);
        constexpr uint8_t kMAC[] = {0x40, 0x2c, 0x76, 0x08, 0x4a, 0xcc};
        std::memcpy(bytes.data() + 18, kMAC, 6);
        put(bytes, 24, 6699, 2);
        put(bytes, 28, 7788, 2);
        put(bytes, 34, 36000, 2);
        bytes[40] = 1;
        bytes[44] = 2;
        bytes[45] = 3;
        bytes[50] = 4;
        bytes[55] = 5;
        bytes[289] = 0;
        put(bytes, 292, 0x12345678abcdULL, 6);
        bytes[300] = 3;
        bytes[301] = 3;
        bytes[302] = 1;
        put(bytes, 303, 4328719365ULL, 6);
        put(bytes, 309, 123456, 4);
        put(bytes, 373, 600, 2);
        for (size_t i = 0; i < 96; ++i)
        {
            put(bytes, 469 + i * 3, i * 10, 2);
        }
        bytes[759] = 1;
        put(bytes, 760, 174, 2); // Manual horizontal example: -1.74 degrees.
        put(bytes, 1044, 1200, 2);
        put(bytes, 1066, 2400, 2);
        put(bytes, 1068, 1210, 2);
        put(bytes, 1080, 2567, 2);
        floatAt(bytes, 1104, 1);
        floatAt(bytes, 1108, .01f);
        floatAt(bytes, 1112, -.02f);
        floatAt(bytes, 1116, .03f);
        bytes[1246] = 0x0f;
        bytes[1247] = 0xf0;
        return bytes;
    }

    std::vector<uint8_t> msop(uint8_t model = 2, uint8_t returns = 0)
    {
        std::vector<uint8_t> bytes(1248, 0);
        bytes[0] = 0x55;
        bytes[1] = 0xaa;
        bytes[2] = 0x05;
        bytes[3] = 0x5a;
        put(bytes, 12, 0x1234, 4);
        bytes[17] = returns;
        put(bytes, 20, 2, 6);
        put(bytes, 26, 100, 4);
        bytes[31] = 0x31;
        bytes[32] = model;
        bytes[38] = 0;
        bytes[39] = 10; // 20 Celsius, signed-magnitude little-endian bit field.
        bytes[40] = 0x80;
        bytes[41] = 0x81; // -3 Celsius.
        const unsigned group = (model == 2 ? 2 : 1) * (returns == 3 ? 2 : 1);
        for (unsigned block = 0; block < 8; ++block)
        {
            const unsigned offset = 42 + 148 * block;
            bytes[offset] = 0xff;
            bytes[offset + 1] = 0xee;
            put(bytes, offset + 2, 9000 + 40 * (block / group), 2);
            for (unsigned lane = 0; lane < 48; ++lane)
            {
                put(bytes, offset + 4 + lane * 3, 0xc000 | 200, 2);
                bytes[offset + 6 + lane * 3] = 123;
            }
        }
        bytes[1230] = 0;
        bytes[1231] = 0xff;
        return bytes;
    }

    std::vector<uint8_t> imu()
    {
        std::vector<uint8_t> bytes(51, 0);
        bytes[0] = 0xaa;
        bytes[1] = 0x55;
        bytes[2] = 0x5a;
        bytes[3] = 0x05;
        put(bytes, 4, 336, 6);
        put(bytes, 10, 489352, 4);
        put(bytes, 14, static_cast<uint32_t>(-22), 4);
        put(bytes, 18, 106, 4);
        put(bytes, 22, static_cast<uint32_t>(-8192), 4);
        put(bytes, 26, static_cast<uint32_t>(-16384), 4);
        put(bytes, 30, 8192, 4);
        put(bytes, 34, 0, 4);
        put(bytes, 38, 3737, 4);
        bytes[42] = 3;
        bytes[43] = 1;
        bytes[44] = 1;
        bytes[45] = 0xed;
        bytes[46] = 4;
        bytes[47] = 1;
        bytes[48] = 0;
        bytes[49] = 0xf0;
        bytes[50] = 0x0f;
        return bytes;
    }

    void testDifop()
    {
        auto bytes = difop();
        Difop difopPacket;
        std::string error = "old error";
        assert(decodeDifop(bytes.data(), bytes.size(), difopPacket, &error));
        assert(error.empty());
        assert(difopPacket.m_sensorIp == "192.168.1.200" &&
               difopPacket.m_destinationIp == "192.168.1.102");
        assert(difopPacket.m_mac == "40:2C:76:08:4A:CC" && difopPacket.m_serial == "12345678ABCD");
        assert(difopPacket.m_msopPort == 6699 && difopPacket.m_difopPort == 7788 &&
               difopPacket.m_rpm == 600 &&
               difopPacket.m_motorSpeed == 600);
        assert(difopPacket.m_mainFirmware == "01:00:00:00:02" &&
               difopPacket.m_baseFirmware == "03:00:00:00:00");
        assert(difopPacket.m_appFirmware == "04:00:00:00:00" &&
               difopPacket.m_motorFirmware == "05:00:00:00:00");
        assert(difopPacket.m_timestampNs == 4328719365123456000ULL && difopPacket.m_timeMode == 3 &&
               difopPacket.m_timeStatus == 1);
        assert(difopPacket.m_returnMode == 3 && difopPacket.m_calibration.m_valid &&
               difopPacket.m_calibration.m_installMode == 0);
        assert(difopPacket.m_calibration.m_vertical[95] == 950 &&
               difopPacket.m_calibration.m_horizontal[1] == -174);
        assert(difopPacket.m_calibration.m_rings[95] == 95 &&
               difopPacket.m_calibration.m_rings[0] == 0);
        assert(difopPacket.m_mainVoltage == 12 && difopPacket.m_inputVoltage == 24 &&
               std::abs(difopPacket.m_baseVoltage - 12.1) < 1e-9);
        assert(std::abs(difopPacket.m_temperature - 25.67) < 1e-9);
        assert(difopPacket.m_imuCalibrationValid && difopPacket.m_imuQuaternion[3] == 1);
        assert(std::abs(difopPacket.m_imuTranslation[1] + .02) < 1e-8);
        assert(std::memcmp(difopPacket.m_raw.data(), bytes.data(), bytes.size()) == 0);
        const auto saved = difopPacket.m_calibration;
        for (size_t size = 0; size < bytes.size(); ++size)
        {
            assert(!decodeDifop(bytes.data(), size, difopPacket));
        }
        assert(!decodeDifop(nullptr, 1248, difopPacket) &&
               !decodeDifop(bytes.data(), 1249, difopPacket));
        for (const unsigned offset : {0u, 7u, 1246u, 1247u})
        {
            auto bad = bytes;
            bad[offset] ^= 1;
            assert(!decodeDifop(bad.data(), bad.size(), difopPacket));
        }
        auto bad = bytes;
        bad[468] = 2;
        assert(!decodeDifop(bad.data(), bad.size(), difopPacket));
        assert(difopPacket.m_calibration ==
               saved); // Invalid calibration never replaces the last good one.
        bad = bytes;
        put(bad, 469, 9001, 2);
        assert(!decodeDifop(bad.data(), bad.size(), difopPacket));
        bad = bytes;
        put(bad, 309, 1000000, 4);
        assert(!decodeDifop(bad.data(), bad.size(), difopPacket));
        bad = bytes;
        put(bad, 303, 0xffffffffffffULL, 6);
        assert(!decodeDifop(bad.data(), bad.size(), difopPacket));
        bad = bytes;
        put(bad, 34, 36001, 2);
        assert(!decodeDifop(bad.data(), bad.size(), difopPacket));
        bad = bytes;
        std::fill(bad.begin() + 468, bad.begin() + 1044, 0);
        assert(decodeDifop(bad.data(), bad.size(), difopPacket) &&
               !difopPacket.m_calibration.m_valid);
        bad = bytes;
        floatAt(bad, 1092, std::numeric_limits<float>::quiet_NaN());
        assert(decodeDifop(bad.data(), bad.size(), difopPacket) &&
               !difopPacket.m_imuCalibrationValid);
        bad = bytes;
        bad[289] = 1;
        assert(decodeDifop(bad.data(), bad.size(), difopPacket) &&
               difopPacket.m_calibration != saved);
    }

    void testMsop()
    {
        auto calibrationBytes = difop();
        Difop difopPacket;
        assert(decodeDifop(calibrationBytes.data(), calibrationBytes.size(), difopPacket));
        auto bytes = msop();
        Msop msopPacket;
        std::string error;
        assert(
            decodeMsop(bytes.data(), bytes.size(), difopPacket.m_calibration, msopPacket, &error));
        assert(msopPacket.m_sequence == 0x1234 && msopPacket.m_sequenceValid &&
               msopPacket.m_lidarType == 0x31 &&
               msopPacket.m_model == 2 && !msopPacket.m_dual);
        assert(msopPacket.m_timestampNs == 2000100000ULL && msopPacket.m_temperature == 20 &&
               msopPacket.m_topTemperature == -3);
        const double radial = std::sqrt(.0075 * .0075 + .00664 * .00664);
        assert(std::abs(msopPacket.m_points[0].m_x) < 1e-6 &&
               std::abs(msopPacket.m_points[0].m_y + 1 + radial) < 1e-6);
        assert(std::abs(msopPacket.m_points[0].m_z - .04532) < 1e-6 &&
               msopPacket.m_points[0].m_range == 1);
        assert(msopPacket.m_points[0].m_feature == 3 && msopPacket.m_points[0].m_intensity == 123);
        assert(msopPacket.m_points[48].m_channel == 48 && msopPacket.m_points[48].m_ring == 48 &&
               msopPacket.m_points[48].m_offsetNs == 41888);
        assert(msopPacket.m_points[8].m_offsetNs == 5712 &&
               msopPacket.m_points[96].m_offsetNs == 111080);
        assert(msopPacket.m_points[383].m_offsetNs == 426536);
        // Encoder-clockwise yaw, horizontal calibration, lens and vertical angles
        // are applied independently.
        const double azimuth = (9000 - 174) * kPi / 18000;
        const double elevation = 10 * kPi / 18000;
        assert(std::abs(msopPacket.m_points[1].m_x - std::cos(elevation) * std::cos(azimuth)) <
               1e-6);
        assert(std::abs(msopPacket.m_points[1].m_z - (std::sin(elevation) + .04532)) < 1e-6);
        auto unaligned = bytes;
        unaligned.insert(unaligned.begin(), 0);
        assert(
            decodeMsop(unaligned.data() + 1, bytes.size(), difopPacket.m_calibration, msopPacket));
        for (size_t size = 0; size < bytes.size(); ++size)
        {
            assert(!decodeMsop(bytes.data(), size, difopPacket.m_calibration, msopPacket));
        }
        assert(!decodeMsop(nullptr, 1248, difopPacket.m_calibration, msopPacket) &&
               !decodeMsop(bytes.data(), 1249, difopPacket.m_calibration, msopPacket));
        for (const unsigned offset : {0u, 3u, 42u, 43u, 1078u, 1230u, 1231u})
        {
            auto bad = bytes;
            bad[offset] ^= 1;
            assert(!decodeMsop(bad.data(), bad.size(), difopPacket.m_calibration, msopPacket));
        }
        auto bad = bytes;
        bad[31] = 0x62;
        assert(!decodeMsop(bad.data(), bad.size(), difopPacket.m_calibration, msopPacket));
        bad = bytes;
        bad[32] = 3;
        assert(!decodeMsop(bad.data(), bad.size(), difopPacket.m_calibration, msopPacket));
        bad = bytes;
        bad[16] = 1;
        assert(!decodeMsop(bad.data(), bad.size(), difopPacket.m_calibration, msopPacket));
        bad = bytes;
        put(bad, 44, 36000, 2);
        assert(!decodeMsop(bad.data(), bad.size(), difopPacket.m_calibration, msopPacket));
        bad = bytes;
        put(bad, 26, 1000000, 4);
        assert(!decodeMsop(bad.data(), bad.size(), difopPacket.m_calibration, msopPacket));
        bad = bytes;
        put(bad, 20, UINT64_MAX / 1000000000, 6);
        put(bad, 26, (UINT64_MAX % 1000000000) / 1000, 4);
        assert(decodeMsop(bad.data(), bad.size(), difopPacket.m_calibration, msopPacket));
        assert(msopPacket.m_timestampNs == UINT64_MAX - UINT64_MAX % 1000);
        assert(msopPacket.m_points[383].m_offsetNs ==
               426536); // Clock selection and addition belong to the driver.
        Calibration empty;
        assert(!decodeMsop(bytes.data(), bytes.size(), empty, msopPacket));
        bad = bytes;
        bad[31] = 0x10;
        assert(decodeMsop(bad.data(), bad.size(), difopPacket.m_calibration, msopPacket));
        put(bad, 12, 65535, 4);
        assert(decodeMsop(bad.data(), bad.size(), difopPacket.m_calibration, msopPacket) &&
               msopPacket.m_sequenceValid);
        put(bad, 12, 65536, 4);
        assert(decodeMsop(bad.data(), bad.size(), difopPacket.m_calibration, msopPacket) &&
               !msopPacket.m_sequenceValid);
    }

    void testModelsAndReturns()
    {
        Difop difopPacket;
        const auto db = difop();
        assert(decodeDifop(db.data(), db.size(), difopPacket));
        Msop msopPacket;
        auto bytes = msop(2, 3);
        assert(decodeMsop(bytes.data(), bytes.size(), difopPacket.m_calibration, msopPacket) &&
               msopPacket.m_dual);
        assert(msopPacket.m_points[0].m_offsetNs ==
               msopPacket.m_points[96].m_offsetNs); // Both returns describe the same firing.
        assert(msopPacket.m_points[48].m_offsetNs == msopPacket.m_points[144].m_offsetNs);
        assert(msopPacket.m_points[192].m_offsetNs == 111080 &&
               msopPacket.m_points[383].m_offsetNs == 204376);
        bytes = msop(1);
        assert(decodeMsop(bytes.data(), bytes.size(), difopPacket.m_calibration, msopPacket));
        assert(msopPacket.m_points[4].m_offsetNs == 7616 &&
               msopPacket.m_points[48].m_channel == 0 &&
               msopPacket.m_points[48].m_offsetNs == 111080);
        assert(msopPacket.m_points[383].m_offsetNs == 874664);
        bytes = msop(1, 3);
        assert(decodeMsop(bytes.data(), bytes.size(), difopPacket.m_calibration, msopPacket));
        assert(msopPacket.m_points[0].m_offsetNs == msopPacket.m_points[48].m_offsetNs &&
               msopPacket.m_points[96].m_offsetNs == 111080);
        bytes = msop(2);
        difopPacket.m_calibration.m_installMode = 1;
        assert(decodeMsop(bytes.data(), bytes.size(), difopPacket.m_calibration, msopPacket));
        assert(msopPacket.m_points[8].m_offsetNs == 11424 &&
               msopPacket.m_points[383].m_offsetNs == 432248);
        difopPacket.m_calibration.m_installMode = 2;
        assert(decodeMsop(bytes.data(), bytes.size(), difopPacket.m_calibration, msopPacket));
        assert(msopPacket.m_points[8].m_offsetNs == 7616 &&
               msopPacket.m_points[383].m_offsetNs == 430344);
        difopPacket.m_calibration.m_installMode = 4;
        assert(!decodeMsop(bytes.data(), bytes.size(), difopPacket.m_calibration, msopPacket));
        difopPacket.m_calibration.m_installMode = 0;
        for (unsigned block = 0; block < 8; ++block)
        {
            put(bytes, 44 + block * 148, (35980 + 40 * (block / 2)) % 36000, 2);
        }
        assert(decodeMsop(bytes.data(), bytes.size(), difopPacket.m_calibration, msopPacket));
        assert(msopPacket.m_points[0].m_x > 0 && msopPacket.m_points[0].m_y > 0);
        assert(msopPacket.m_points[96].m_x > 0 && msopPacket.m_points[96].m_y < 0 &&
               msopPacket.m_points[96].m_offsetNs == 111080);
        // A configured 90-degree blind interval delays the next firing by 25ms at 600rpm.
        difopPacket.m_calibration.m_fovStart = 9000;
        difopPacket.m_calibration.m_fovEnd = 36000;
        for (unsigned block = 0; block < 8; ++block)
        {
            put(bytes, 44 + block * 148, block < 2 ? 35980 : 9000 + (block / 2 - 1) * 40, 2);
        }
        assert(decodeMsop(bytes.data(), bytes.size(), difopPacket.m_calibration, msopPacket));
        assert(msopPacket.m_points[96].m_offsetNs == 25000000);
    }

    void testImu()
    {
        auto bytes = imu();
        Imu decoded;
        assert(decodeImu(bytes.data(), bytes.size(), decoded));
        assert(decoded.m_sequence == 66797 && decoded.m_timestampNs == 336489352000ULL);
        assert(decoded.m_outputRate == 3 && decoded.m_accelRange == 1 && decoded.m_gyroRange == 1);
        assert(decoded.m_temperatureRaw == 3737);
        assert(std::abs(decoded.m_acceleration[2] + 9.80665) < 1e-10);
        assert(std::abs(decoded.m_angularVelocity[0] + 250 * kPi / 180) < 1e-10);
        assert(std::abs(decoded.m_angularVelocity[1] - 125 * kPi / 180) < 1e-10);
        for (size_t size = 0; size < bytes.size(); ++size)
        {
            assert(!decodeImu(bytes.data(), size, decoded));
        }
        assert(!decodeImu(nullptr, 51, decoded) && !decodeImu(bytes.data(), 52, decoded));
        for (const unsigned offset : {0u, 3u, 49u, 50u})
        {
            auto bad = bytes;
            bad[offset] ^= 1;
            assert(!decodeImu(bad.data(), bad.size(), decoded));
        }
        for (const unsigned offset : {42u, 43u, 44u})
        {
            auto bad = bytes;
            bad[offset] = 4;
            assert(!decodeImu(bad.data(), bad.size(), decoded));
        }
        auto bad = bytes;
        put(bad, 10, 1000000, 4);
        assert(!decodeImu(bad.data(), bad.size(), decoded));
        bad = bytes;
        put(bad, 4, 0xffffffffffffULL, 6);
        assert(!decodeImu(bad.data(), bad.size(), decoded));
        for (unsigned scale = 0; scale < 4; ++scale)
        {
            bytes[43] = bytes[44] = static_cast<uint8_t>(scale);
            assert(decodeImu(bytes.data(), bytes.size(), decoded));
            assert(std::abs(decoded.m_acceleration[2] + (2u << scale) * 9.80665 / 4) < 1e-10);
        }
    }

    void testCapture(const std::string &directory)
    {
        std::ifstream calibrationFile(directory + "/7788.bin", std::ios::binary);
        std::vector<uint8_t> raw((std::istreambuf_iterator<char>(calibrationFile)), {});
        Difop difopPacket;
        assert(decodeDifop(raw.data(), raw.size(), difopPacket) &&
               difopPacket.m_calibration.m_valid);
        std::ifstream packets(directory + "/packets.bin", std::ios::binary);
        assert(packets.good());
        uint8_t header[12];
        size_t msopCount = 0;
        size_t imuCount = 0;
        size_t difopCount = 0;
        while (packets.read(reinterpret_cast<char *>(header), 12))
        {
            const unsigned port = header[8] | (static_cast<unsigned>(header[9]) << 8);
            const unsigned size = header[10] | (static_cast<unsigned>(header[11]) << 8);
            std::vector<uint8_t> packet(size);
            assert(packets.read(reinterpret_cast<char *>(packet.data()), size));
            if (port == 6699)
            {
                Msop msopPacket;
                assert(decodeMsop(packet.data(), size, difopPacket.m_calibration, msopPacket));
                ++msopCount;
            }
            else if (port == 7788)
            {
                assert(decodeDifop(packet.data(), size, difopPacket));
                ++difopCount;
            }
            else if (port == 6688)
            {
                Imu imuPacket;
                assert(decodeImu(packet.data(), size, imuPacket));
                ++imuCount;
            }
        }
        assert(packets.gcount() == 0 && msopCount && difopCount && imuCount);
        std::cout << "Captured packets decoded: " << msopCount << " MSOP, " << difopCount
                  << " DIFOP, " << imuCount << " IMU\n";
    }
}

int main(int argc, char **argv)
{
    testDifop();
    testMsop();
    testModelsAndReturns();
    testImu();
    if (argc > 1)
    {
        testCapture(argv[1]);
    }
    std::cout << "Airy protocol tests passed\n";
}
