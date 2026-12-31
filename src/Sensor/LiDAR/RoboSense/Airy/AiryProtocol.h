#ifndef OPENKAI_SENSOR_LI_DAR_ROBO_SENSE_AIRY_AIRY_PROTOCOL_H
#define OPENKAI_SENSOR_LI_DAR_ROBO_SENSE_AIRY_AIRY_PROTOCOL_H

// Wire layouts follow the Airy User Guide v1.0 (2025). Firing schedules,
// optical-center dimensions and fields absent from that guide were checked
// against RoboSense's decoder_RSAIRY.hpp (reference only; no SDK dependency).
// The numerical firing tables below are adapted from that BSD-licensed source:
// Copyright (c) 2020 RoboSense. All rights reserved.
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
// 1. Redistributions of source code must retain the above copyright notice,
//    this list of conditions and the following disclaimer.
// 2. Redistributions in binary form must reproduce the above copyright notice,
//    this list of conditions and the following disclaimer in the documentation
//    and/or other materials provided with the distribution.
// 3. Neither the names of RoboSense, Suteng Innovation Technology, nor its
//    contributors may be used to endorse or promote products derived from this
//    software without specific prior written permission.
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
// AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
// IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
// ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE
// LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
// CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
// SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
// INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
// CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
// ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
// POSSIBILITY OF SUCH DAMAGE.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>

namespace kai
{
    namespace airy
    {
        constexpr std::size_t kMsopSize = 1248;
        constexpr std::size_t kDifopSize = 1248;
        constexpr std::size_t kImuSize = 51;
        constexpr std::size_t kBlockCount = 8;
        constexpr std::size_t kPointCount = 384;
        constexpr uint32_t kFiringPeriodNs = 111080;
        constexpr double kPi = 3.14159265358979323846;

        inline uint16_t u16(const uint8_t *pBytes)
        {
            return (static_cast<uint16_t>(pBytes[0]) << 8) | pBytes[1];
        }

        inline uint32_t u32(const uint8_t *pBytes)
        {
            return (static_cast<uint32_t>(u16(pBytes)) << 16) | u16(pBytes + 2);
        }

        inline uint32_t le32(const uint8_t *pBytes)
        {
            return static_cast<uint32_t>(pBytes[0]) | (static_cast<uint32_t>(pBytes[1]) << 8) |
                   (static_cast<uint32_t>(pBytes[2]) << 16) |
                   (static_cast<uint32_t>(pBytes[3]) << 24);
        }

        inline int64_t i32(const uint8_t *pBytes)
        {
            const uint32_t value = u32(pBytes);
            return value <= INT32_MAX ? static_cast<int64_t>(value)
                                      : static_cast<int64_t>(value) - 4294967296LL;
        }

        inline float f32(const uint8_t *pBytes)
        {
            const uint32_t value = u32(pBytes);
            float result;
            std::memcpy(&result, &value, sizeof(result));
            return result;
        }

        inline bool fail(std::string *error, const char *message)
        {
            if (error)
            {
                *error = message;
            }
            return false;
        }

        inline bool timestamp(const uint8_t *pBytes, uint64_t &nanoseconds)
        {
            uint64_t seconds = 0;
            for (std::size_t i = 0; i < 6; ++i)
            {
                seconds = (seconds << 8) | pBytes[i];
            }
            // The MSOP table says ns, but the appendix, vendor decoder, and captured
            // MSOP/DIFOP/IMU timestamps establish microseconds for this wire field.
            const uint64_t fraction = u32(pBytes + 6);
            if (fraction >= 1000000 || seconds > (UINT64_MAX - fraction * 1000) / 1000000000)
            {
                return false;
            }
            nanoseconds = seconds * 1000000000 + fraction * 1000;
            return true;
        }

        inline std::string ipString(const uint8_t *pBytes)
        {
            return std::to_string(pBytes[0]) + "." + std::to_string(pBytes[1]) + "." +
                   std::to_string(pBytes[2]) +
                   "." + std::to_string(pBytes[3]);
        }

        inline std::string hexString(const uint8_t *pBytes, std::size_t size,
                                     bool separators = false)
        {
            static constexpr char kDigits[] = "0123456789ABCDEF";
            std::string result;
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

        struct Calibration
        {
            bool operator==(const Calibration &other) const
            {
                return m_valid == other.m_valid && m_installMode == other.m_installMode &&
                       m_rpm == other.m_rpm &&
                m_fovStart == other.m_fovStart &&
                       m_fovEnd == other.m_fovEnd &&
                m_vertical == other.m_vertical &&
                       m_horizontal == other.m_horizontal;
            }

            bool operator!=(const Calibration &other) const
            {
                return !(*this == other);
            }

            bool m_valid = false;
            uint8_t m_installMode = 0xff; // 0: normal, 1: side, 2: Airy M; 0xff: legacy M schedule.
            uint16_t m_rpm = 600;
            uint16_t m_fovStart = 0;
            uint16_t m_fovEnd = 36000;
            std::array<int16_t, 96> m_vertical{};
            std::array<int16_t, 96> m_horizontal{}; // Signed hundredths of a degree.
            std::array<uint16_t, 96> m_rings{};
        };

        struct Difop
        {
            Calibration m_calibration;
            std::string m_sensorIp;
            std::string m_destinationIp;
            std::string m_mac;
            std::string m_serial;
            std::string m_mainFirmware;
            std::string m_baseFirmware;
            std::string m_appFirmware;
            std::string m_motorFirmware;
            uint16_t m_msopPort = 0;
            uint16_t m_difopPort = 0;
            uint16_t m_rpm = 0;
            uint16_t m_motorSpeed = 0;
            uint8_t m_returnMode = 0;
            uint8_t m_timeMode = 0;
            uint8_t m_timeStatus = 0;
            uint64_t m_timestampNs = 0;
            double m_mainVoltage = 0;
            double m_inputVoltage = 0;
            double m_baseVoltage = 0;
            double m_temperature = 0;
            // Raw DIFOP XYZW, convention not specified by the manual.
            std::array<double, 4> m_imuQuaternion{};
            std::array<double, 3> m_imuTranslation{};
            bool m_imuCalibrationValid = false;
            std::array<uint8_t, kDifopSize> m_raw{};
        };

        inline bool decodeDifop(const uint8_t *pPacket, std::size_t size, Difop &result,
                                std::string *error = nullptr)
        {
            static constexpr uint8_t kMagic[] = {0xa5, 0xff, 0x00, 0x5a, 0x11, 0x11, 0x55, 0x55};
            if (!pPacket || size != kDifopSize)
            {
                return fail(error, "Airy DIFOP must contain 1248 bytes");
            }
            if (std::memcmp(pPacket, kMagic, 8) || pPacket[1246] != 0x0f || pPacket[1247] != 0xf0)
            {
                return fail(error, "Invalid Airy DIFOP header or tail");
            }
            Difop decoded;
            decoded.m_rpm = u16(pPacket + 8);
            decoded.m_sensorIp = ipString(pPacket + 10);
            decoded.m_destinationIp = ipString(pPacket + 14);
            decoded.m_mac = hexString(pPacket + 18, 6, true);
            decoded.m_msopPort = u16(pPacket + 24);
            decoded.m_difopPort = u16(pPacket + 28);
            decoded.m_mainFirmware = hexString(pPacket + 40, 5, true);
            decoded.m_baseFirmware = hexString(pPacket + 45, 5, true);
            decoded.m_appFirmware = hexString(pPacket + 50, 5, true);
            decoded.m_motorFirmware = hexString(pPacket + 55, 5, true);
            decoded.m_serial = hexString(pPacket + 292, 6);
            decoded.m_returnMode = pPacket[300];
            decoded.m_timeMode = pPacket[301];
            decoded.m_timeStatus = pPacket[302];
            if (!timestamp(pPacket + 303, decoded.m_timestampNs))
            {
                return fail(error, "Invalid Airy DIFOP timestamp");
            }
            decoded.m_motorSpeed = u16(pPacket + 373);
            decoded.m_mainVoltage = u16(pPacket + 1044) * 0.01;
            decoded.m_inputVoltage = u16(pPacket + 1066) * 0.01;
            decoded.m_baseVoltage = u16(pPacket + 1068) * 0.01;
            decoded.m_temperature = u16(pPacket + 1080) * 0.01;
            Calibration &calibration = decoded.m_calibration;
            calibration.m_installMode = pPacket[289];
            calibration.m_rpm = decoded.m_rpm;
            calibration.m_fovStart = u16(pPacket + 32);
            calibration.m_fovEnd = u16(pPacket + 34);
            if (calibration.m_fovStart > 36000 || calibration.m_fovEnd > 36000)
            {
                return fail(error, "Invalid Airy field-of-view angles");
            }
            bool nonzero = false;
            for (std::size_t channel = 0; channel < 96; ++channel)
            {
                const uint8_t *pVertical = pPacket + 468 + channel * 3;
                const uint8_t *pHorizontal = pPacket + 756 + channel * 3;
                if (pVertical[0] > 1 || pHorizontal[0] > 1 || u16(pVertical + 1) > 9000 ||
                    u16(pHorizontal + 1) > 18000)
                {
                    return fail(error, "Invalid Airy channel calibration");
                }
                calibration.m_vertical[channel] =
                    static_cast<int16_t>(
                        (pVertical[0] ? -1 : 1) * static_cast<int>(u16(pVertical + 1)));
                calibration.m_horizontal[channel] =
                    static_cast<int16_t>(
                        (pHorizontal[0] ? -1 : 1) * static_cast<int>(u16(pHorizontal + 1)));
                nonzero |=
                    calibration.m_vertical[channel] != 0 || calibration.m_horizontal[channel] != 0;
            }
            calibration.m_valid = nonzero;
            for (std::size_t channel = 0; channel < 96; ++channel)
            {
                for (std::size_t other = 0; other < 96; ++other)
                {
                    calibration.m_rings[channel] +=
                        calibration.m_vertical[other] < calibration.m_vertical[channel];
                }
            }
            double norm = 0;
            bool finite = true;
            for (std::size_t i = 0; i < 4; ++i)
            {
                decoded.m_imuQuaternion[i] = f32(pPacket + 1092 + 4 * i);
                finite &= std::isfinite(decoded.m_imuQuaternion[i]);
                norm += decoded.m_imuQuaternion[i] * decoded.m_imuQuaternion[i];
            }
            for (std::size_t i = 0; i < 3; ++i)
            {
                decoded.m_imuTranslation[i] = f32(pPacket + 1108 + 4 * i);
                finite &= std::isfinite(decoded.m_imuTranslation[i]);
            }
            decoded.m_imuCalibrationValid = finite && norm > 0.5 && norm < 1.5;
            std::memcpy(decoded.m_raw.data(), pPacket, size);
            result = decoded;
            if (error)
            {
                error->clear();
            }
            return true;
        }

        struct Point
        {
            float m_x = 0;
            float m_y = 0;
            float m_z = 0;
            float m_range = 0;
            uint8_t m_intensity = 0;
            uint8_t m_feature = 0;
            uint8_t m_channel = 0;
            uint16_t m_ring = 0;
            // The driver applies these offsets to the selected sensor or host clock.
            uint32_t m_offsetNs = 0;
        };

        struct Msop
        {
            uint32_t m_sequence = 0;
            bool m_sequenceValid = false;
            uint64_t m_timestampNs = 0;
            uint8_t m_model = 0;
            uint8_t m_returnMode = 0;
            uint8_t m_lidarType = 0;
            bool m_dual = false;
            float m_temperature = 0;
            float m_topTemperature = 0;
            std::array<Point, kPointCount> m_points{};
        };

        inline bool validMsopHeader(const uint8_t *pBytes, std::size_t size)
        {
            static constexpr uint8_t kMagic[] = {0x55, 0xaa, 0x05, 0x5a};
            return pBytes && size == kMsopSize && std::memcmp(pBytes, kMagic, 4) == 0 &&
                   (pBytes[31] == 0x10 ||
                    pBytes[31] == 0x31); // 0x31 verified on the connected Airy.
        }

        inline float temperature(const uint8_t *pBytes)
        {
            const unsigned magnitude =
                (static_cast<unsigned>(pBytes[1] & 0x7f) << 5) | (pBytes[0] >> 3);
            return (pBytes[1] & 0x80 ? -1.0f : 1.0f) * static_cast<float>(magnitude) * 0.0625f;
        }

        inline uint32_t firingOffsetNs(uint8_t model, uint8_t installMode, unsigned channel)
        {
            // One simultaneous firing group contains four channels in 48-beam mode,
            // eight in 96-beam mode. Table values are integral nanoseconds.
            static constexpr uint32_t kStandardNs[] = {0, 7616, 16184, 24752, 33320, 42840,
                                                       52360, 61880, 71400, 79968, 88536, 97104};
            static constexpr uint32_t kNormalNs[] = {0, 5712, 12376, 19040, 25704, 33320,
                                                     41888, 50456, 59024, 70448, 81872, 93296};
            static constexpr uint32_t kSideNs[] = {0, 11424, 22848, 34272, 45696, 54264,
                                                   62832, 71400, 79016, 85680, 92344, 99008};
            if (model == 1)
            {
                return kStandardNs[channel / 4];
            }
            const unsigned group = channel / 8;
            if (installMode == 0)
            {
                return kNormalNs[group];
            }
            return installMode == 1 ? kSideNs[group] : kStandardNs[group];
        }

        inline bool decodeMsop(const uint8_t *pPacket, std::size_t size,
                               const Calibration &calibration,
                               Msop &result, std::string *error = nullptr)
        {
            if (!validMsopHeader(pPacket, size))
            {
                return fail(error, "Invalid Airy MSOP size, header or sensor type");
            }
            if (pPacket[16] != 0)
            {
                return fail(error, "Airy packet is not point-cloud data");
            }
            if (pPacket[32] != 1 && pPacket[32] != 2)
            {
                return fail(error, "Unsupported Airy channel model (expected 48 or 96 beams)");
            }
            if (pPacket[1230] != 0x00 || pPacket[1231] != 0xff)
            {
                return fail(error, "Invalid Airy MSOP tail");
            }
            if (!calibration.m_valid)
            {
                return fail(error, "Airy channel calibration is not available; wait for DIFOP");
            }
            if (calibration.m_installMode > 2 && calibration.m_installMode != 0xff)
            {
                return fail(error, "Unsupported Airy installation mode");
            }
            Msop decoded;
            decoded.m_sequence = u32(pPacket + 12);
            decoded.m_sequenceValid = decoded.m_sequence <= 65535;
            decoded.m_model = pPacket[32];
            decoded.m_lidarType = pPacket[31];
            decoded.m_returnMode = pPacket[17];
            decoded.m_dual = decoded.m_returnMode == 3;
            decoded.m_temperature = temperature(pPacket + 38);
            decoded.m_topTemperature = temperature(pPacket + 40);
            if (!timestamp(pPacket + 20, decoded.m_timestampNs))
            {
                return fail(error, "Invalid Airy MSOP timestamp");
            }
            std::array<uint16_t, kBlockCount> azimuths{};
            for (std::size_t block = 0; block < kBlockCount; ++block)
            {
                const uint8_t *pBlock = pPacket + 42 + block * 148;
                if (pBlock[0] != 0xff || pBlock[1] != 0xee || u16(pBlock + 2) >= 36000)
                {
                    return fail(error, "Invalid Airy block marker or azimuth");
                }
                azimuths[block] = u16(pBlock + 2);
            }

            const unsigned channelBlocks = decoded.m_model == 2 ? 2 : 1;
            const unsigned groupBlocks = channelBlocks * (decoded.m_dual ? 2 : 1);
            const double rotations = (calibration.m_rpm ? calibration.m_rpm : 600) / 60.0;
            const int nominalStep =
                static_cast<int>(std::lround(36000.0 * rotations * kFiringPeriodNs * 1e-9));
            unsigned fovSpan = calibration.m_fovEnd > calibration.m_fovStart
                                   ? calibration.m_fovEnd - calibration.m_fovStart
                                   :
            calibration.m_fovEnd + 36000 - calibration.m_fovStart;
            if (fovSpan == 0)
            {
                fovSpan = 36000;
            }
            const double blindNs = (36000 - fovSpan) * 1e9 / (36000.0 * rotations);
            const double radialCenter = std::sqrt(0.0075 * 0.0075 + 0.00664 * 0.00664);
            uint64_t groupOffset = 0;
            for (unsigned group = 0; group < kBlockCount; group += groupBlocks)
            {
                int step = nominalStep;
                uint64_t elapsed = kFiringPeriodNs;
                if (group + groupBlocks < kBlockCount)
                {
                    step = (static_cast<int>(azimuths[group + groupBlocks]) - azimuths[group] +
                            36000) %
                           36000;
                    // Cropped FOV packets can cross the skipped angular sector.
                    // The next firing resumes after the configured blind interval.
                    if (step > 100)
                    {
                        step = nominalStep;
                        if (fovSpan < 36000)
                        {
                            elapsed = static_cast<uint64_t>(std::llround(blindNs));
                        }
                    }
                }
                for (unsigned local = 0; local < groupBlocks; ++local)
                {
                    const unsigned block = group + local;
                    for (unsigned lane = 0; lane < 48; ++lane)
                    {
                        const unsigned channel =
                            lane + (decoded.m_model == 2 && block % 2 ? 48 : 0);
                        const uint32_t firing =
                            firingOffsetNs(decoded.m_model, calibration.m_installMode, channel);
                        const uint64_t offset = groupOffset + firing;
                        if (offset > UINT32_MAX)
                        {
                            return fail(error, "Airy point time offset overflow");
                        }
                        const uint8_t *raw = pPacket + 42 + block * 148 + 4 + lane * 3;
                        Point &point = decoded.m_points[block * 48 + lane];
                        const uint16_t packedDistance = u16(raw);
                        point.m_range = (packedDistance & 0x3fff) * 0.005f;
                        point.m_intensity = raw[2];
                        point.m_feature = static_cast<uint8_t>(packedDistance >> 14);
                        point.m_channel = static_cast<uint8_t>(channel);
                        point.m_ring = calibration.m_rings[channel];
                        point.m_offsetNs = static_cast<uint32_t>(offset);
                        // Encoder angles increase clockwise. Keep the sensor's
                        // right-handed XYZ frame, including its optical-center offset.
                        const int encoder =
                            azimuths[block] +
                            static_cast<int>(static_cast<double>(step) * firing / kFiringPeriodNs);
                        const double azimuth =
                            (encoder + calibration.m_horizontal[channel]) * kPi / 18000.0;
                        const double elevation = calibration.m_vertical[channel] * kPi / 18000.0;
                        const double encoderRadians = encoder * kPi / 18000.0;
                        point.m_x = static_cast<float>(point.m_range * std::cos(elevation) *
                                                           std::cos(azimuth) +
                                                       radialCenter * std::cos(encoderRadians));
                        point.m_y = static_cast<float>(-point.m_range * std::cos(elevation) *
                                                           std::sin(azimuth) -
                                                       radialCenter * std::sin(encoderRadians));
                        point.m_z =
                            static_cast<float>(point.m_range * std::sin(elevation) + 0.04532);
                    }
                }
                groupOffset += elapsed;
            }
            result = decoded;
            if (error)
            {
                error->clear();
            }
            return true;
        }

        struct Imu
        {
            uint64_t m_timestampNs = 0;
            uint32_t m_sequence = 0;
            std::array<double, 3> m_acceleration{};
            std::array<double, 3> m_angularVelocity{}; // m/s^2 and rad/s, native IMU axes.
            uint8_t m_outputRate = 0;
            uint8_t m_accelRange = 0;
            uint8_t m_gyroRange = 0;
            int32_t m_temperatureRaw = 0;
        };

        inline bool decodeImu(const uint8_t *pBytes, std::size_t size, Imu &result,
                              std::string *error = nullptr)
        {
            static constexpr uint8_t kMagic[] = {0xaa, 0x55, 0x5a, 0x05};
            if (!pBytes || size != kImuSize)
            {
                return fail(error, "Airy IMU must contain 51 bytes");
            }
            if (std::memcmp(pBytes, kMagic, 4) || pBytes[49] != 0xf0 || pBytes[50] != 0x0f)
            {
                return fail(error, "Invalid Airy IMU header or tail");
            }
            if (pBytes[42] > 3 || pBytes[43] > 3 || pBytes[44] > 3)
            {
                return fail(error, "Invalid Airy IMU rate or full-scale code");
            }
            Imu decoded;
            if (!timestamp(pBytes + 4, decoded.m_timestampNs))
            {
                return fail(error, "Invalid Airy IMU timestamp");
            }
            decoded.m_outputRate = pBytes[42];
            decoded.m_accelRange = pBytes[43];
            decoded.m_gyroRange = pBytes[44];
            decoded.m_sequence = le32(pBytes + 45); // Confirmed 200 Hz counter in live packets.
            decoded.m_temperatureRaw = static_cast<int32_t>(i32(pBytes + 38));
            const double accelerationScale =
                static_cast<double>(2u << decoded.m_accelRange) * 9.80665 / 32768.0;
            const double angularScale =
                static_cast<double>(250u << decoded.m_gyroRange) * kPi / (32768.0 * 180.0);
            for (unsigned axis = 0; axis < 3; ++axis)
            {
                decoded.m_acceleration[axis] = i32(pBytes + 14 + axis * 4) * accelerationScale;
                decoded.m_angularVelocity[axis] = i32(pBytes + 26 + axis * 4) * angularScale;
            }
            result = decoded;
            if (error)
            {
                error->clear();
            }
            return true;
        }
    }
}
#endif
