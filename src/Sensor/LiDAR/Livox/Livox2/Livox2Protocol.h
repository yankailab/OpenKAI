#ifndef OPENKAI_SENSOR_LI_DAR_LIVOX_LIVOX2_LIVOX2_PROTOCOL_H
#define OPENKAI_SENSOR_LI_DAR_LIVOX_LIVOX2_LIVOX2_PROTOCOL_H

#include "../../../../Dependencies/CRC.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace kai::livox2
{
    // Livox SDK2 wire fields are little-endian and frequently unaligned.
    inline uint16_t u16(const uint8_t *pBytes)
    {
        return static_cast<uint16_t>(pBytes[0]) | (static_cast<uint16_t>(pBytes[1]) << 8);
    }

    inline uint32_t u32(const uint8_t *pBytes)
    {
        return static_cast<uint32_t>(u16(pBytes)) | (static_cast<uint32_t>(u16(pBytes + 2)) << 16);
    }

    inline uint64_t u64(const uint8_t *pBytes)
    {
        return static_cast<uint64_t>(u32(pBytes)) | (static_cast<uint64_t>(u32(pBytes + 4)) << 32);
    }

    inline bool validCommand(const uint8_t *pBytes, size_t size, bool crc = true)
    {
        if (!pBytes || size < 24 || size > 1368 || pBytes[0] != 0xaa || pBytes[1] != 0 ||
            u16(pBytes + 2) != size ||
            pBytes[10] > 1 || pBytes[11] != 1)
        {
            return false;
        }
        if (!crc)
        {
            return true;
        }
        return CRC::Calculate(pBytes, 18, CRC::CRC_16_CCITTFALSE()) == u16(pBytes + 18) &&
               (size == 24 ? 0 : CRC::Calculate(pBytes + 24, size - 24, CRC::CRC_32())) ==
                   u32(pBytes + 20);
    }

    inline size_t pointSize(uint8_t type)
    {
        switch (type)
        {
        case 0:
            return 24;
        case 1:
            return 14;
        case 2:
            return 8;
        case 3:
            return 10;
        default:
            return 0;
        }
    }

    inline bool validData(const uint8_t *pBytes, size_t size, bool crc = true)
    {
        if (!pBytes || size < 36 || size > 1380 || pBytes[0] != 0 || u16(pBytes + 1) != size ||
            pBytes[11] > 2)
        {
            return false;
        }
        const size_t stride = pointSize(pBytes[10]);
        const size_t count = u16(pBytes + 5);
        // Point capture-time validity is selected by the stream consumer;
        // keep the IMU clock requirement.
        if (!stride || !count || count > 1344 / stride || size != 36 + count * stride ||
            (pBytes[10] == 0 && !u64(pBytes + 28)))
        {
            return false;
        }
        if (u64(pBytes + 28) > UINT64_MAX - static_cast<uint64_t>(u16(pBytes + 3)) * 100)
        {
            return false;
        }
        // Mid-360 firmware omits the point-cloud checksum (zero), but supplies
        // IMU checksums. Check every checksum supplied by the device.
        const uint32_t checksum = u32(pBytes + 24);
        return !crc || (!checksum && pBytes[10] != 0) ||
               CRC::Calculate(pBytes + 28, size - 28, CRC::CRC_32()) == checksum;
    }

    inline uint64_t pointTime(uint64_t first, uint16_t interval, uint16_t count, size_t index)
    {
        // time_interval spans the FIRST through LAST point, in 0.1 microseconds.
        return first +
               (count > 1 ? static_cast<uint64_t>(interval) * 100 * index / (count - 1) : 0);
    }
}
#endif
