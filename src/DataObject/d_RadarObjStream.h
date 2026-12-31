#ifndef OPENKAI_DATA_OBJECT_D_RADAR_OBJ_STREAM_H
#define OPENKAI_DATA_OBJECT_D_RADAR_OBJ_STREAM_H

#include "d_DataObjStream.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace kai
{
    // AFM711 CAN coordinates: longitudinal is forward, lateral is right.
    // The published protocol does not provide object elevation or height.
    struct RADAR_OBJ
    {
        uint8_t m_id = 0;
        uint8_t m_sensorId = 0;
        uint8_t m_dynamic = 0;
        uint8_t m_interfaceVersion = 0;
        uint16_t m_measurementCounter = 0;
        float m_longitudinal = 0;
        float m_lateral = 0;
        float m_vLong = 0;
        float m_vLat = 0;
        float m_rcs = 0;
        uint64_t m_tStamp = 0;

        float range() const
        {
            return std::hypot(m_longitudinal, m_lateral);
        }

        float radialVelocity() const
        {
            const float r = range();
            return r > 0 ? (m_longitudinal * m_vLong + m_lateral * m_vLat) / r : 0;
        }
    };

    struct RADAR_SCAN
    {
        uint8_t m_sensorId = 0;
        uint8_t m_interfaceVersion = 0;
        uint8_t m_expected = 0;
        uint16_t m_measurementCounter = 0;
        uint64_t m_tStamp = 0;
        bool m_complete = false;
        string m_reason;
        vector<RADAR_OBJ> m_objects;
    };

    class d_RadarObjStream : public d_DataObjStream<RADAR_OBJ>
    {
    public:
        d_RadarObjStream();
        bool loadConfig() override;
        bool saveConfig(bool bExport = false) override;
        bool clear(size_t nBuf = 0);
        // Atomically retain object history and replace the current scan, including empty scans.
        void publish(const RADAR_SCAN &scan);
        RADAR_SCAN latest();

    private:
        uint32_t m_nBuf = 4096;
        RADAR_SCAN m_latest;
    };
}
#endif
