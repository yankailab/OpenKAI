#ifndef OPENKAI_SENSOR_RADAR_NANORADAR_W_AFM711_H
#define OPENKAI_SENSOR_RADAR_NANORADAR_W_AFM711_H

#include "../../../Base/w_ModuleBase.h"
#include "../../../DataObject/d_CANFrameStream.h"
#include "../../../DataObject/d_RadarObjStream.h"

#include <array>
#include <deque>
#include <set>
#include <cstdint>
#include <mutex>
#include <string>

namespace kai
{
    // SR71/AFM711 CAN protocol v1.1 (2025-08-25), standard classic CAN.
    class w_AFM711 : public w_ModuleBase
    {
        friend struct AFM711TestAccess;

    public:
        w_AFM711() = default;
        ~w_AFM711() override;
        bool loadConfig() override;
        bool saveConfig(bool bExport) override; // launch file only; never writes sensor NVM
        bool link(InstanceMgr *mgr) override;
        bool check() override;
        bool start() override;
        void stop() override;
        void console(void *console) override;
        void jsonCmd(const json &request, void *endpoint) override;

    private:
        void update() override;

        static void *run(void *self)
        {
            static_cast<w_AFM711 *>(self)->update();
            return nullptr;
        }

        void receive(const CAN_FRAME &frame);
        void service(uint64_t now);
        void publish(bool complete, const string &reason);
        void transmit(CAN_FRAME frame);
        void readParameters();
        json snapshot(uint64_t now) const;
        json config() const;
        void saveSensor(const json &request, uint64_t now);
        void sendNext(uint64_t now);
        void finishWrite();
        void acknowledge(uint32_t id, const uint8_t *data, uint64_t stamp);

        mutable std::recursive_mutex m_mutex;
        d_CANFrameStream *m_pCANin = nullptr;
        d_CANFrameStream *m_pCANout = nullptr;
        d_RadarObjStream *m_pRadarout = nullptr;
        int m_sensorId = 0;
        uint64_t m_cursor = 0;
        uint64_t m_lastTx = 0;
        uint64_t m_lastRx = 0;
        uint64_t m_lastState = 0;
        uint64_t m_timeoutNs = 3 * kNsPerSec;
        uint64_t m_scanTimeoutNs = 250000000;
        RADAR_SCAN m_scan;
        bool m_assembling = false;
        std::set<uint8_t> m_seen;
        json m_state = json::object();
        json m_firmware = json::array();
        json m_regions = json::object();
        json m_parameters = json::object();
        std::array<uint64_t, 4> m_regionStamp{};
        uint64_t m_frames = 0;
        uint64_t m_scans = 0;
        uint64_t m_incomplete = 0;
        uint64_t m_invalid = 0;
        uint64_t m_duplicates = 0;
        uint64_t m_orphans = 0;

        struct Write
        {
            CAN_FRAME m_frame;
            uint32_t m_replyId = 0;
            json m_expected;
            int m_parameter = -1;
        };

        std::deque<Write> m_writes;
        uint64_t m_writeStamp = 0;
        uint64_t m_parameterStamp = 0;
        std::set<string> m_saveRequests;
        std::deque<string> m_saveRequestOrder;
        json m_save = {{"status", "idle"}, {"message", "No sensor writes requested"}};
    };
}
#endif
