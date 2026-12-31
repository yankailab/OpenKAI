#ifndef OPENKAI_SENSOR_LI_DAR_LIVOX_LIVOX1_LIVOX1_PROTOCOL_H
#define OPENKAI_SENSOR_LI_DAR_LIVOX_LIVOX1_LIVOX1_PROTOCOL_H

// Standalone implementation of the public Livox legacy Ethernet protocol (v1.3).
// https://github.com/Livox-SDK/Livox-SDK/wiki/Livox-SDK-Communication-Protocol
// No Livox SDK headers, binaries or packed native structs are required.
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <vector>

namespace kai::livox1
{
    constexpr size_t kCommandHeaderSize = 11;
    constexpr size_t kCommandOverhead = 15;
    constexpr size_t kDataHeaderSize = 18;
    constexpr size_t kMaxPacketSize = 1400;

    enum Device : uint8_t
    {
        Hub = 0,
        Mid40 = 1,
        Tele15 = 2,
        Horizon = 3,
        Mid70 = 6,
        Avia = 7,
        Unknown = 255
    };

    enum CommandType : uint8_t
    {
        Request = 0, Ack = 1, Message = 2
    };

    enum General : uint8_t
    {
        Broadcast = 0, Handshake = 1, DeviceInfo = 2, Heartbeat = 3,
        Sampling = 4,
        Coordinate = 5,
        Disconnect = 6,
        Abnormal = 7,
        WriteParameter = 11,
        ReadParameter = 12
    };

    enum Lidar : uint8_t
    {
        WorkMode = 0,
        SetFan = 4,
        GetFan = 5,
        SetReturn = 6,
        GetReturn = 7,
        SetImu = 8,
        GetImu = 9
    };

    inline uint16_t u16(const uint8_t *pBytes)
    {
        return static_cast<uint16_t>(pBytes[0]) | static_cast<uint16_t>(pBytes[1]) << 8;
    }

    inline uint32_t u32(const uint8_t *pBytes)
    {
        return static_cast<uint32_t>(u16(pBytes)) | static_cast<uint32_t>(u16(pBytes + 2)) << 16;
    }

    inline uint64_t u64(const uint8_t *pBytes)
    {
        return static_cast<uint64_t>(u32(pBytes)) | static_cast<uint64_t>(u32(pBytes + 4)) << 32;
    }

    inline int32_t i32(const uint8_t *pBytes)
    {
        uint32_t bits = u32(pBytes);
        int32_t value;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }

    inline int64_t i64(const uint8_t *pBytes)
    {
        uint64_t bits = u64(pBytes);
        int64_t value;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }

    inline float f32(const uint8_t *pBytes)
    {
        uint32_t bits = u32(pBytes);
        float value;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }

    inline void put16(uint8_t *pBytes, uint16_t value)
    {
        pBytes[0] = static_cast<uint8_t>(value);
        pBytes[1] = static_cast<uint8_t>(value >> 8);
    }

    inline void put32(uint8_t *pBytes, uint32_t value)
    {
        put16(pBytes, static_cast<uint16_t>(value));
        put16(pBytes + 2, static_cast<uint16_t>(value >> 16));
    }

    inline uint16_t crc16(const uint8_t *pBytes, size_t nBytes)
    {
        uint16_t crc = 0x4c49;
        while (nBytes--)
        {
            crc ^= *pBytes++;
            for (unsigned b = 0; b < 8; ++b)
            {
                crc = (crc >> 1) ^ ((crc & 1) ? 0x8408 : 0);
            }
        }
        return crc;
    }

    inline uint32_t crc32(const uint8_t *pBytes, size_t nBytes)
    {
        uint32_t crc = 0x564f580a ^ 0xffffffffu;
        while (nBytes--)
        {
            crc ^= *pBytes++;
            for (unsigned b = 0; b < 8; ++b)
            {
                crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0);
            }
        }
        return crc ^ 0xffffffffu;
    }

    inline bool validCommand(const uint8_t *pBytes, size_t nBytes, bool checkCRC = true)
    {
        return pBytes && nBytes >= kCommandOverhead && nBytes <= kMaxPacketSize &&
               pBytes[0] == 0xaa && pBytes[1] == 1 &&
               u16(pBytes + 2) == nBytes && pBytes[4] <= Message && (!checkCRC ||
            (crc16(pBytes, 7) == u16(pBytes + 7) &&
                              crc32(pBytes, nBytes - 4) == u32(pBytes + nBytes - 4)));
    }

    inline std::vector<uint8_t> makeCommand(uint8_t set, uint8_t id, uint8_t type,
                                            uint16_t sequence,
                                            const std::vector<uint8_t> &payload = {})
    {
        if (payload.size() > kMaxPacketSize - kCommandOverhead || type > Message)
        {
            throw std::length_error("Invalid Livox1 command");
        }
        std::vector<uint8_t> result(kCommandOverhead + payload.size());
        auto *pData = result.data();
        pData[0] = 0xaa;
        pData[1] = 1;
        put16(pData + 2, static_cast<uint16_t>(result.size()));
        pData[4] = type;
        put16(pData + 5, sequence);
        put16(pData + 7, crc16(pData, 7));
        pData[9] = set;
        pData[10] = id;
        if (!payload.empty())
        {
            std::memcpy(pData + 11, payload.data(), payload.size());
        }
        put32(pData + result.size() - 4, crc32(pData, result.size() - 4));
        return result;
    }

    inline size_t pointSize(uint8_t type)
    {
        constexpr size_t kSizes[] = {13, 9, 14, 10, 28, 16, 24, 42, 22};
        return type < 9 ? kSizes[type] : 0;
    }

    inline size_t pointCount(uint8_t type)
    {
        constexpr size_t kCounts[] = {100, 100, 96, 96, 48, 48, 1, 30, 30};
        return type < 9 ? kCounts[type] : 0;
    }

    inline size_t returns(uint8_t type)
    {
        if (type == 4 || type == 5)
        {
            return 2;
        }
        if (type == 7 || type == 8)
        {
            return 3;
        }
        return type == 6 ? 0 : 1;
    }

    inline bool supportedDevice(uint8_t device)
    {
        return device == Mid40 || device == Tele15 || device == Horizon || device == Mid70 ||
               device == Avia;
    }

    inline bool hasImu(uint8_t device)
    {
        return device == Tele15 || device == Horizon || device == Avia;
    }

    inline bool hasFan(uint8_t device)
    {
        return device == Mid40 || device == Tele15 || device == Horizon;
    }

    inline bool supportsData(uint8_t device, uint8_t type)
    {
        if (!supportedDevice(device) || type > 8)
        {
            return false;
        }
        if (type <= 1)
        {
            return device == Mid40;
        }
        if (type == 6)
        {
            return hasImu(device);
        }
        if (type >= 7)
        {
            return device == Avia;
        }
        return device != Mid40;
    }

    inline bool timestamp(const uint8_t *pTimestamp, uint8_t type, uint64_t &out)
    {
        if (!pTimestamp)
        {
            return false;
        }
        if (type == 0 || type == 1)
        {
            out = u64(pTimestamp);
            return true;
        }
        if (type == 4)
        {
            const int64_t offset = i64(pTimestamp);
            if (offset <= -1000000000LL)
            {
                return false;
            }
            // One second of headroom represents compensated IMU timestamps < 0.
            // The driver unwraps subsequent PPS seconds using one shared clock.
            // Positive offsets can exceed one second when the PPS signal is
            // lost. Perform the addition unsigned to avoid int64 overflow.
            out = offset >= 0 ? static_cast<uint64_t>(offset) + 1000000000ULL
                              : static_cast<uint64_t>(1000000000LL + offset);
            return true;
        }
        if (type != 3)
        {
            return false;
        }
        const int year = 2000 + pTimestamp[0];
        const int month = pTimestamp[1];
        const int day = pTimestamp[2];
        const int hour = pTimestamp[3];
        const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
        const int days[] = {31, 28 + static_cast<int>(leap), 31, 30, 31, 30, 31, 31, 30, 31, 30,
                            31};
        const uint64_t micros = u32(pTimestamp + 4);
        if (month < 1 || month > 12 || day < 1 || day > days[month - 1] || hour > 23 ||
            micros >= 3600000000ULL)
        {
            return false;
        }
        int64_t totalDays = 0;
        for (int y = 1970; y < year; ++y)
        {
            totalDays += 365 + (y % 4 == 0 && (y % 100 != 0 || y % 400 == 0));
        }
        for (int m = 1; m < month; ++m)
        {
            totalDays += days[m - 1];
        }
        const uint64_t seconds = static_cast<uint64_t>((totalDays + day - 1) * 86400 + hour * 3600);
        if (seconds > (std::numeric_limits<uint64_t>::max() - micros * 1000) / 1000000000ULL)
        {
            return false;
        }
        out = seconds * 1000000000ULL + micros * 1000;
        return true;
    }

    inline bool validData(const uint8_t *pBytes, size_t nBytes)
    {
        if (!pBytes || nBytes < kDataHeaderSize || nBytes > kMaxPacketSize || pBytes[0] != 5 ||
            pBytes[1] < 1 || pBytes[1] > 9 ||
            pBytes[2] < 1 || pBytes[2] > 3 || pBytes[9] > 8)
        {
            return false;
        }
        uint64_t stamp;
        return nBytes == kDataHeaderSize + pointSize(pBytes[9]) * pointCount(pBytes[9]) &&
               timestamp(pBytes + 10, pBytes[8], stamp) &&
               stamp <= std::numeric_limits<uint64_t>::max() - 1000000ULL;
    }

    inline uint64_t pointTime(uint64_t first, uint8_t device, uint8_t type, size_t index)
    {
        const size_t echoes = returns(type);
        const uint64_t rate = device == Mid40 || device == Mid70 ? 100000 : 240000;
        // Echoes of one laser firing have identical times. Integer division is
        // performed once, avoiding cumulative rounding of 4.166666... us.
        return first + (echoes ? (index / echoes) * 1000000000ULL / rate : 0);
    }

    struct Point
    {
        float m_x = 0;
        float m_y = 0;
        float m_z = 0;
        uint8_t m_reflectivity = 0;
        uint8_t m_tag = 0;
    };

    inline bool decodePoint(const uint8_t *pPoint, uint8_t type, size_t echo, Point &point)
    {
        if (!pPoint || type > 8 || echo >= returns(type))
        {
            return false;
        }
        point = {};
        if (type == 0 || type == 2 || type == 4 || type == 7)
        {
            pPoint += echo * 14;
            point.m_x = i32(pPoint) * 0.001f;
            point.m_y = i32(pPoint + 4) * 0.001f;
            point.m_z = i32(pPoint + 8) * 0.001f;
            point.m_reflectivity = pPoint[12];
            if (type != 0)
            {
                point.m_tag = pPoint[13];
            }
            return true;
        }
        const bool multiple = type == 5 || type == 8;
        const uint16_t theta = u16(pPoint + (multiple ? 0 : 4));
        const uint16_t phi = u16(pPoint + (multiple ? 2 : 6));
        if (theta > 18000 || phi > 36000)
        {
            return false;
        }
        const uint8_t *depth = pPoint + (multiple ? 4 + echo * 6 : 0);
        const float r = u32(depth) * 0.001f;
        const float t = theta * 0.00017453292519943296f;
        const float a = phi * 0.00017453292519943296f;
        point.m_x = r * std::sin(t) * std::cos(a);
        point.m_y = r * std::sin(t) * std::sin(a);
        point.m_z = r * std::cos(t);
        point.m_reflectivity = multiple ? depth[4] : pPoint[8];
        if (type != 1)
        {
            point.m_tag = multiple ? depth[5] : pPoint[9];
        }
        return true;
    }
}
#endif
