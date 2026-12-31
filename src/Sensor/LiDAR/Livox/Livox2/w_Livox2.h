/*
 * w_Livox2.h
 *
 *  Created on: Jan 19, 2024
 *      Author: yankai
 */

#ifndef OPENKAI_SENSOR_LI_DAR_LIVOX_LIVOX2_W_LIVOX2_H
#define OPENKAI_SENSOR_LI_DAR_LIVOX_LIVOX2_W_LIVOX2_H

#include "../../../../Universe/w_TransformRigid.h"
#include "../../../../DataObject/d_PCLStream.h"
#include "../../../../DataObject/d_IMUStream.h"
#include "../../../../Dependencies/SensorFusion/SensorFusion.h"
#include "../../../../Dependencies/CRC.h"
#include "../../../../Utility/util.h"
#include "../../../../Utility/utilNet.h"

#include "livox_lidar_def.h"
#include "Livox2Protocol.h"
#include "../../../IMU/IMUPreview.h"
#include <array>
#include <map>
#include <mutex>

constexpr int kLvx2BufferSize = 1380;
constexpr int kLvx2DataSize = 1344;
constexpr int kLvx2SerialSize = 16;
constexpr int kLvx2CommandHeaderSize = 24;
constexpr int kLvx2DataHeaderSize = 28;
constexpr int kLvx2Sof = 0xAA;

constexpr int kLvx2CmdReq = 0x00;
constexpr int kLvx2CmdAck = 0x01;

constexpr int kLvx2CmdDiscover = 0x0000;
constexpr int kLvx2CmdSet = 0x0100;
constexpr int kLvx2CmdGet = 0x0101;
constexpr int kLvx2CmdPush = 0x0102;

constexpr int kLvx2CmdReboot = 0x0200;
constexpr int kLvx2CmdRstFactory = 0x0201;
constexpr int kLvx2CmdSetGosTstamp = 0x0202;
constexpr int kLvx2CmdGetLog = 0x0300;

constexpr int kLvx2RetSuccess = 0x00;

namespace kai
{
	struct LIVOX2_DATA
	{
		uint8_t m_version;
		uint16_t m_length;
		uint16_t m_timeInterval; /**< unit: 0.1 us */
		uint16_t m_dotNum;
		uint16_t m_udpCnt;
		uint8_t m_frameCnt;
		uint8_t m_dataType;
		uint8_t m_timeType;
		uint8_t m_rsvd[12];
		uint32_t m_crc32;
		uint8_t m_timestamp[8];
		uint8_t m_data[kLvx2DataSize];
	};

	struct LIVOX2_CMD
	{
		uint8_t m_sof;
		uint8_t m_version;
		uint16_t m_length;
		uint32_t m_seqNum;
		uint16_t m_cmdId;
		uint8_t m_cmdType;
		uint8_t m_senderType;
		char m_rsvd[6];
		uint16_t m_crc16H;
		uint32_t m_crc32D;
		uint8_t m_data[kLvx2DataSize];
		int m_iD;

		void init(uint16_t cmdID, uint8_t cmdType, uint32_t seqNum)
		{
            memset(this, 0, sizeof(*this));
			m_sof = kLvx2Sof;
			m_version = 0;
			m_length = kLvx2CommandHeaderSize;
			m_seqNum = seqNum;
			m_cmdId = cmdID;
			m_cmdType = cmdType; // REQ
			m_senderType = 0x00; // Host computer
			m_iD = 0;
		}

		void calcCRC(void)
		{
			m_crc16H = CRC::Calculate(this, 18, CRC::CRC_16_CCITTFALSE());
			m_crc32D = 0;
			if (m_length > kLvx2CommandHeaderSize)
				m_crc32D = CRC::Calculate(m_data, m_length - kLvx2CommandHeaderSize, CRC::CRC_32());
		}

		void addData(const void *pD, int nD)
		{
            if (nD < 0 || m_iD + nD > kLvx2DataSize) throw std::length_error("Livox command payload too large");
			memcpy(&m_data[m_iD], pD, nD);
			m_iD += nD;
			m_length += nD;
		}

		void addData(uint16_t v)
		{
			addData(&v, 2);
		}

		void addData(uint8_t v)
		{
			addData(&v, 1);
		}
	};

	enum LVX2_STATE
	{
		lvxState_deviceQuery = 0,
		lvxState_init = 1,
		lvxState_work = 2,
	};

	struct LVX2_CONFIG
	{
		uint8_t m_pclDataType;
		uint8_t m_patternMode;
		uint32_t m_hostIP;
		uint16_t m_hostPortState;
		uint16_t m_hostPortPCL;
		uint16_t m_hostPortIMU;
		uint8_t m_frameRate;
		uint8_t m_detectMode;
		uint8_t m_workModeAfterBoot;
		uint8_t m_workMode;
		uint8_t m_imuDataEn;

		void init(void)
		{
			m_pclDataType = kLivoxLidarCartesianCoordinateHighData;
			m_patternMode = kLivoxLidarScanPatternNoneRepetive;
			m_hostIP = 0;
			m_hostPortState = 56201;
			m_hostPortPCL = 56301;
			m_hostPortIMU = 56401;
			m_frameRate = kLivoxLidarFrameRate25Hz;
			m_detectMode = kLivoxLidarDetectNormal;
			m_workModeAfterBoot = kLivoxLidarWorkModeAfterBootNormal;
			m_workMode = kLivoxLidarNormal;
			m_imuDataEn = 1;
		}
	};

	class w_Livox2 : public w_ModuleBase
	{
        friend struct Livox2TestAccess;
	public:
		w_Livox2();
		~w_Livox2() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool check(void) override;
		virtual bool start(void) override;
        void stop(void) override;
		virtual void console(void *pConsole) override;
        void jsonCmd(const json &j, void *pJSONbase) override;
		virtual void clear(void);

		LVX2_CONFIG getConfig(void);
		void setConfig(const LVX2_CONFIG &cfg);

    private:
        enum SocketChannel { Query, Command, Push, PointCloud, Imu, SocketCount };
        bool openSockets(string &error);
        void closeSockets();
        bool sendDatagram(SocketChannel channel, uint16_t port, const LIVOX2_CMD &cmd);
        void update() override;
        static void *getUpdate(void *self) { static_cast<w_Livox2 *>(self)->update(); return nullptr; }
        void receive(size_t channel);
        void service(uint64_t now);
        bool recvLivoxCmd(const uint8_t *bytes, size_t length, LIVOX2_CMD *cmd, bool parity = true);
        bool recvLivoxData(const uint8_t *bytes, size_t length, LIVOX2_DATA *data, bool parity = true);
        void sendDeviceQuery();
        void handleDeviceQuery(const LIVOX2_CMD &cmd);
        void sendCommand(LIVOX2_CMD cmd);
        void setLvxByte(uint16_t key, uint8_t value);
        void setLvxHost();
        void configureDevice();
        void getLvxConfig();
        void handleCtrlCmdAck(const LIVOX2_CMD &cmd);
        void handleInfo(const uint8_t *data, size_t length, uint16_t count);
        void handlePushCmd(const LIVOX2_CMD &cmd);
        void handlePointCloudData(const LIVOX2_DATA &data);
        void handleIMUdata(const LIVOX2_DATA &data);
        json configValues() const;
        json controlSchema() const;
        json imuValues() const;
        bool applyConfig(const json &patch, bool live, json &errors);

    protected:
        w_TransformRigid *m_pTf = nullptr;
        d_PCLStream *m_pPCLout = nullptr;
        std::array<int, SocketCount> m_sockets{{-1, -1, -1, -1, -1}};
        bool m_started = false;
        uint32_t m_hostIP = 0; // Actual local address, resolved from the route when lvxHostIP is zero.
        uint16_t m_queryPort = 56000;
        uint16_t m_hostPortCmd = 56101;
        int m_receiveBufferBytes = 4194304;
        uint64_t m_lastDiscovery = 0;

        // All driver state is protected by m_mutex, including console snapshots.
        mutable std::recursive_mutex m_mutex;
        LVX2_STATE m_lvxState = lvxState_deviceQuery;
        uint64_t m_timeoutNs = 10 * kNsPerSec;
        uint64_t m_lastRx = 0;
        uint64_t m_lastQuery = 0;
        uint32_t m_sequence = 0;
        struct PendingCommand
        {
            LIVOX2_CMD m_command;
            uint64_t m_sent = 0;
            unsigned m_attempts = 1;
        };
        std::map<uint32_t, PendingCommand> m_pending;
        bool m_configFailed = false;
        string m_lastError;
        json m_observed = json::object();

        string m_lvxSN;
        string m_detectedSN;
        uint32_t m_lvxIP = 0;
        uint16_t m_lvxCmdPort = 0;
        uint8_t m_lvxDevType = 0;
        LVX2_CONFIG m_lvxCfg;

        Quaterniond m_mountOrientation = Quaterniond::Identity();
        bool m_bIMUpreview = false;
        bool m_bIMUstab = false;
        IMUPreview m_imuPreview;
        uint64_t m_tIMU = 0;
        uint64_t m_lastIMUrx = 0;
        d_IMUStream *m_pIMUout = nullptr;

        Vector3f m_vColorDefault = Vector3f::Ones();
        Vector2f m_vRangeD = Vector2f(0.1f, 200.0f);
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
