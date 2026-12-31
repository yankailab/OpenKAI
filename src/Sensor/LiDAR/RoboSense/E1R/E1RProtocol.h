#ifndef OPENKAI_SENSOR_LI_DAR_ROBO_SENSE_E1_R_E1_R_PROTOCOL_H
#define OPENKAI_SENSOR_LI_DAR_ROBO_SENSE_E1_R_E1_R_PROTOCOL_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>

namespace kai
{
    namespace e1r
    {
        // E1R User Guide v1.0 (2025-01-02), sections 4.3.1 and 4.3.2.
        // These are UDP payload sizes, excluding Ethernet/IP/UDP headers.
        constexpr std::size_t kMsopSize = 1200;
        constexpr std::size_t kDifopSize = 256;
        constexpr std::size_t kPointCount = 96;

        // Read bytes explicitly: network fields may be unaligned and are big-endian.
        inline uint16_t u16(const uint8_t *pBytes)
        {
            return (static_cast<uint16_t>(pBytes[0]) << 8) | static_cast<uint16_t>(pBytes[1]);
        }

        inline uint32_t u32(const uint8_t *pBytes)
        {
            return (static_cast<uint32_t>(u16(pBytes)) << 16) |
                   static_cast<uint32_t>(u16(pBytes + 2));
        }

        inline int32_t i16(const uint8_t *pBytes)
        {
            const uint16_t value = u16(pBytes);
            return value < 0x8000 ? static_cast<int32_t>(value)
                                  : static_cast<int32_t>(value) - 65536;
        }

        inline bool fail(std::string *error, const char *message)
        {
            if (error)
            {
                *error = message;
            }
            return false;
        }

        // Six bytes of seconds followed by four bytes of microseconds, both BE.
        // Keep the timestamp integral to preserve microsecond precision.
        inline bool timestamp(const uint8_t *pBytes, uint64_t &result)
        {
            uint64_t seconds = 0;
            for (std::size_t i = 0; i < 6; ++i)
            {
                seconds = (seconds << 8) | pBytes[i];
            }
            const uint32_t micros = u32(pBytes + 6);
            if (micros >= 1000000 ||
                seconds > (std::numeric_limits<uint64_t>::max() - micros) / 1000000)
            {
                return false;
            }
            result = seconds * 1000000 + micros;
            return true;
        }

        struct Point
        {
            float m_x = 0;
            float m_y = 0;
            float m_z = 0;
            float m_range = 0;
            uint8_t m_intensity = 0;
            uint8_t m_attribute = 0;
            // The driver applies these offsets to the selected sensor or host clock.
            uint16_t m_offsetUs = 0;
        };

        struct Msop
        {
            // PktCnt starts at zero for each frame; its maximum is not specified.
            uint16_t m_sequence = 0;
            uint16_t m_version = 0;
            uint8_t m_returnMode = 0;
            uint8_t m_timeMode = 0;
            bool m_frameSync = false;
            int m_temperature = 0;
            uint64_t m_timestampUs = 0;
            std::array<Point, kPointCount> m_points{};
            uint16_t m_dataLength = 0;
            uint16_t m_counter = 0;
            uint32_t m_dataId = 0;
            uint32_t m_crc32 = 0;
        };

        inline bool decodeMsop(const uint8_t *pPacket, std::size_t size, Msop &result,
                               std::string *error = nullptr)
        {
            static constexpr uint8_t kMagic[] = {0x55, 0xaa, 0x5a, 0xa5};
            if (!pPacket || size != kMsopSize)
            {
                return fail(error, "E1R MSOP must contain 1200 bytes");
            }
            if (std::memcmp(pPacket, kMagic, sizeof(kMagic)))
            {
                return fail(error, "Invalid E1R MSOP header");
            }
            if (pPacket[30] != 0x62)
            {
                return fail(error, "MSOP is not an E1R packet (LiDAR type must be 0x62)");
            }

            Msop decoded;
            decoded.m_sequence = u16(pPacket + 4);
            decoded.m_version = u16(pPacket + 6);
            decoded.m_returnMode = pPacket[8];
            decoded.m_timeMode = pPacket[9];
            if (!timestamp(pPacket + 10, decoded.m_timestampUs))
            {
                return fail(error, "Invalid E1R MSOP timestamp");
            }
            decoded.m_frameSync = pPacket[20] == 1;
            decoded.m_temperature = static_cast<int>(pPacket[31]) - 80;

            for (std::size_t i = 0; i < kPointCount; ++i)
            {
                const uint8_t *block = pPacket + 32 + 12 * i;
                Point &point = decoded.m_points[i];
                point.m_offsetUs = u16(block);
                point.m_range = static_cast<float>(u16(block + 2)) * 0.005f;
                const float scale = point.m_range / 32768.0f;
                point.m_x = static_cast<float>(i16(block + 4)) * scale;
                point.m_y = static_cast<float>(i16(block + 6)) * scale;
                point.m_z = static_cast<float>(i16(block + 8)) * scale;
                point.m_intensity = block[10];
                point.m_attribute = block[11];
            }

            // The manual lists E2E Profile4 trailer fields but does not specify CRC
            // coverage/initialization. Preserve them for diagnostics; do not claim
            // CRC integrity or reject firmware that leaves the trailer unpopulated.
            decoded.m_dataLength = u16(pPacket + 1188);
            decoded.m_counter = u16(pPacket + 1190);
            decoded.m_dataId = u32(pPacket + 1192);
            decoded.m_crc32 = u32(pPacket + 1196);
            result = decoded;
            if (error)
            {
                error->clear();
            }
            return true;
        }

        inline std::string ipString(const uint8_t *pBytes)
        {
            return std::to_string(pBytes[0]) + "." + std::to_string(pBytes[1]) + "." +
                   std::to_string(pBytes[2]) + "." + std::to_string(pBytes[3]);
        }

        inline std::string hexString(const uint8_t *pBytes, std::size_t size, bool separators)
        {
            static constexpr char kDigits[] = "0123456789ABCDEF";
            std::string result;
            result.reserve(size * (separators ? 3 : 2));
            for (std::size_t i = 0; i < size; ++i)
            {
                if (separators && i)
                {
                    result += ':';
                }
                result += kDigits[pBytes[i] >> 4];
                result += kDigits[pBytes[i] & 15];
            }
            return result;
        }

        struct Difop
        {
            std::string m_sensorIp;
            std::string m_netmask;
            std::string m_mac;
            std::string m_msopIp;
            std::string m_difopIp;
            std::string m_serial;
            std::string m_firmware;
            uint16_t m_msopLocalPort = 0;
            uint16_t m_msopPort = 0;
            uint16_t m_difopLocalPort = 0;
            uint16_t m_difopPort = 0;
            uint8_t m_frameRate = 0;
            uint8_t m_returnMode = 0;
            uint8_t m_timeMode = 0;
            uint8_t m_timeStatus = 0;
            uint8_t m_phyMode = 0;
            uint64_t m_timestampUs = 0;
            std::array<uint8_t, kDifopSize> m_raw{};
        };

        inline bool decodeDifop(const uint8_t *pPacket, std::size_t size, Difop &result,
                                std::string *error = nullptr)
        {
            // The guide names the recognition header without listing its bytes.
            // Verified against the vendor's RSE1 decoder (reference only):
            // github.com/RoboSense-LiDAR/rs_driver/.../decoder/decoder_RSE1.hpp
            static constexpr uint8_t kMagic[] = {0xa5, 0xff, 0x00, 0x5a, 0x11, 0x11, 0x55, 0x55};
            if (!pPacket || size != kDifopSize)
            {
                return fail(error, "E1R DIFOP must contain 256 bytes");
            }
            if (std::memcmp(pPacket, kMagic, sizeof(kMagic)))
            {
                return fail(error, "Invalid E1R DIFOP header");
            }

            Difop decoded;
            decoded.m_firmware =
                std::to_string(pPacket[16]) + "." + std::to_string(pPacket[17]) +
                                 "." + std::to_string(pPacket[18]);
            decoded.m_serial = hexString(pPacket + 20, 6, false);
            decoded.m_sensorIp = ipString(pPacket + 44);
            decoded.m_netmask = ipString(pPacket + 48);
            decoded.m_mac = hexString(pPacket + 52, 6, true);
            decoded.m_msopIp = ipString(pPacket + 58);
            decoded.m_msopLocalPort = u16(pPacket + 62);
            decoded.m_msopPort = u16(pPacket + 64);
            decoded.m_difopIp = ipString(pPacket + 66);
            decoded.m_difopLocalPort = u16(pPacket + 70);
            decoded.m_difopPort = u16(pPacket + 72);
            decoded.m_frameRate = pPacket[99];
            decoded.m_returnMode = pPacket[100];
            decoded.m_timeMode = pPacket[101];
            decoded.m_timeStatus = pPacket[102];
            if (!timestamp(pPacket + 103, decoded.m_timestampUs))
            {
                return fail(error, "Invalid E1R DIFOP timestamp");
            }
            decoded.m_phyMode = pPacket[113];
            std::memcpy(decoded.m_raw.data(), pPacket, size);
            result = decoded;
            if (error)
            {
                error->clear();
            }
            return true;
        }

        // E1R's published protocol defines MSOP and DIFOP as output only. Do not
        // reuse another RoboSense model's UCWP messages: no E1R configuration-write
        // format, port, checksum or acknowledgement is documented in this guide.
    }
}
#endif
