#ifndef OPENKAI_SENSOR_LI_DAR_LIVOX_LIVOX1_W_LIVOX1_H
#define OPENKAI_SENSOR_LI_DAR_LIVOX_LIVOX1_W_LIVOX1_H

#include "../../../../Universe/w_TransformRigid.h"
#include "../../../../DataObject/d_PCLStream.h"
#include "../../../../DataObject/d_IMUStream.h"
#include "../../../../Utility/util.h"
#include "../../../../Utility/utilNet.h"
#include "../../../IMU/IMUPreview.h"
#include "Livox1Protocol.h"

#include <array>
#include <map>
#include <mutex>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace kai
{
    struct LVX1_CONFIG
    {
        uint32_t m_hostIP = 0;
        uint16_t m_hostPortPCL = 56001;
        uint16_t m_hostPortIMU = 56002;
        uint8_t m_coordinate = 0;
        uint8_t m_returnMode = 0;
        uint8_t m_scanPattern = 0;
        uint8_t m_workMode = 1;
        uint8_t m_imuDataEn = 1;
        bool m_sampling = true;
        bool m_fan = true;
        bool m_highSensitivity = true;
    };

    class w_Livox1 : public w_ModuleBase
    {
        friend struct Livox1TestAccess;

    public:
        w_Livox1();
        ~w_Livox1() override;
        bool loadConfig() override;
        bool saveConfig(bool bExport) override;
        bool link(InstanceMgr *manager) override;
        bool check() override;
        bool start() override;
        void stop() override;
        virtual void clear();
        void console(void *console) override;
        void jsonCmd(const json &request, void *endpoint) override;
        LVX1_CONFIG getConfig();
        void setConfig(const LVX1_CONFIG &config);

    private:
        enum SocketChannel
        {
            Broadcast, Command, PointCloud, Imu, SocketCount
        };
        enum class State
        {
            Discovering, Handshaking, Initializing, Configuring, Connected
        };

        struct PendingCommand
        {
            vector<uint8_t> m_bytes;
            uint64_t m_sent = 0;
            unsigned m_attempts = 1;
            bool m_setting = false;
            bool m_switching = false;
            string m_key;
        };

        bool openSockets(string &error);
        void closeSockets();
        bool sendDatagram(const vector<uint8_t> &bytes);
        void update() override;

        static void *getUpdate(void *self)
        {
            static_cast<w_Livox1 *>(self)->update();
            return nullptr;
        }

        void receive(size_t channel);
        void service(uint64_t now);
        void reconnect(const string &reason);
        bool recvLivoxCmd(const uint8_t *bytes, size_t length);
        bool recvLivoxData(const uint8_t *bytes, size_t length);
        void handleBroadcast(const uint8_t *bytes, size_t length);
        void handleCtrlCmdAck(const uint8_t *bytes, size_t length);
        void sendCommand(uint8_t set, uint8_t id, const vector<uint8_t> &payload = {},
                         bool setting = false, const string &key = "");
        void sendHandshake();
        void configureDevice();
        void finishConfiguration();
        void setLvxValue(const string &key);
        void querySetting(const string &key);
        bool supportsSetting(const string &key) const;
        void handlePointCloudData(const uint8_t *bytes, size_t length);
        void handleIMUData(const uint8_t *bytes, size_t length);
        uint64_t dataTimestamp(const uint8_t *bytes);
        void resetClocks();
        json configValues() const;
        json controlSchema() const;
        json imuValues() const;
        bool applyConfig(const json &patch, bool live, json &errors);

        w_TransformRigid *m_pTf = nullptr;
        d_PCLStream *m_pPCLout = nullptr;
        d_IMUStream *m_pIMUout = nullptr;
        mutable std::recursive_mutex m_mutex;
        std::array<int, SocketCount> m_sockets{{-1, -1, -1, -1}};
        bool m_started = false;
        State m_state = State::Discovering;
        LVX1_CONFIG m_lvxCfg;
        string m_lvxSN;
        string m_detectedSN;
        uint32_t m_lvxIP = 0;
        uint32_t m_hostIP = 0;
        uint16_t m_broadcastPort = 55000;
        uint16_t m_lvxCmdPort = 65000;
        uint16_t m_hostPortCmd = 56000;
        int m_receiveBufferBytes = 4194304;
        uint8_t m_lvxDevType = livox1::Unknown;
        uint8_t m_workState = 0;
        std::array<uint8_t, 4> m_firmware{};
        bool m_firmwareKnown = false;
        bool m_configFailed = false;
        bool m_samplingSent = false;
        uint16_t m_sequence = 0;
        std::map<uint16_t, PendingCommand> m_pending;
        uint64_t m_timeoutNs = 10 * kNsPerSec;
        uint64_t m_lastRx = 0;
        uint64_t m_lastHeartbeat = 0;
        string m_lastError;
        json m_observed = json::object();

        Quaterniond m_mountOrientation = Quaterniond::Identity();
        bool m_bIMUPreview = false;
        bool m_bIMUStab = false;
        IMUPreview m_imuPreview;
        uint64_t m_tIMU = 0;
        uint64_t m_lastIMURx = 0;
        uint8_t m_timeType = 255;
        uint64_t m_ppsAnchorHost = 0;
        int64_t m_ppsAnchorOffset = 0;
        Vector3f m_vColorDefault = Vector3f::Ones();
        Vector2f m_vRangeD = Vector2f(0.1f, 500.0f);
        bool m_bReflectivity = true;
        uint64_t m_tLastPCL = 0;
        uint64_t m_pointPackets = 0;
        uint64_t m_points = 0;
        uint64_t m_imuSamples = 0;
        uint64_t m_invalidPackets = 0;
        uint64_t m_outOfOrderPackets = 0;
        uint64_t m_commandErrors = 0;
        uint64_t m_commandRetries = 0;
    };
}
#endif
