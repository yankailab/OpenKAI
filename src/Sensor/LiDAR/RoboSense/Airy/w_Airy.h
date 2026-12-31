// Native RoboSense Airy UDP driver. No RoboSense SDK is required.
#ifndef OPENKAI_SENSOR_LI_DAR_ROBO_SENSE_AIRY_W_AIRY_H
#define OPENKAI_SENSOR_LI_DAR_ROBO_SENSE_AIRY_W_AIRY_H

#include "../../../../Universe/w_TransformRigid.h"
#include "../../../../DataObject/d_PCLStream.h"
#include "../../../../DataObject/d_IMUStream.h"
#include "../../../IMU/IMUPreview.h"
#include "AiryProtocol.h"

#include <mutex>
#include <cstdint>
#include <string>

namespace kai
{
    class w_Airy : public w_ModuleBase
    {
        friend struct AiryTestAccess;

    public:
        w_Airy();
        ~w_Airy() override;
        bool loadConfig() override;
        bool saveConfig(bool bExport) override;
        bool link(InstanceMgr *pM) override;
        bool check() override;
        bool start() override;
        void stop() override;
        void console(void *pConsole) override;
        void jsonCmd(const json &request, void *pJSONBase) override;
        void clear();

    protected:
        w_TransformRigid *m_pTf = nullptr;

    private:
        json configValues() const;
        json controlSchema() const;
        json statusValues() const;
        bool applyConfig(const json &patch, bool live, json &errors);
        bool openSockets(const json &config, string &error);
        void closeSockets();
        void update() override;

        static void *getUpdate(void *self)
        {
            static_cast<w_Airy *>(self)->update();
            return nullptr;
        }

        void receive(int socket, int kind);
        void handleMSOP(const airy::Msop &packet, uint64_t receivedNs);
        void handleDIFOP(const airy::Difop &packet, uint64_t receivedNs);
        void handleIMU(const airy::Imu &packet, uint64_t receivedNs);
        json imuValues() const;
        void resetIMUPreview();
        void resetSensor(bool bClearOutput);

        mutable std::recursive_mutex m_mutex;
        d_PCLStream *m_pPCLout = nullptr;
        d_IMUStream *m_pIMUout = nullptr;
        json m_config;
        json m_observed = json::object();
        int m_msopSocket = -1;
        int m_difopSocket = -1;
        int m_imuSocket = -1;
        uint64_t m_socketGeneration = 0;
        bool m_started = false;
        bool m_timedOut = false;
        string m_selectedIP;
        string m_lastError;
        uint64_t m_lastMSOP = 0;
        uint64_t m_lastDIFOP = 0;
        uint64_t m_lastIMU = 0;
        uint64_t m_lastIMUStamp = 0;
        uint64_t m_lastPacketNs = 0;
        uint32_t m_lastSequence = 0;
        bool m_haveSequence = false;
        bool m_havePacket = false;
        airy::Calibration m_calibration;
        airy::Imu m_latestIMU;
        // Viewer-only fusion, independent of raw d_IMUStream and cloud transforms.
        bool m_bIMUPreview = false;
        IMUPreview m_imuPreview;
        Quaterniond m_imuLeveling = Quaterniond::Identity();
        uint64_t m_previewStamp = 0;
        bool m_haveIMULeveling = false;
        uint64_t m_pointPackets = 0;
        uint64_t m_difopPackets = 0;
        uint64_t m_imuPackets = 0;
        uint64_t m_imuSamples = 0;
        uint64_t m_uncalibratedPackets = 0;
        uint64_t m_imuOutOfOrder = 0;
        uint64_t m_points = 0;
        uint64_t m_droppedPackets = 0;
        uint64_t m_invalidPackets = 0;
        uint64_t m_outOfOrderPackets = 0;
        uint64_t m_clockResets = 0;
    };
}
#endif
