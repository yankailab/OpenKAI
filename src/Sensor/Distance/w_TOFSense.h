// w_TOFSense.h
// Created on: July 15, 2020
// Author: yankai

#ifndef OPENKAI_SENSOR_DISTANCE_W_TOF_SENSE_H
#define OPENKAI_SENSOR_DISTANCE_W_TOF_SENSE_H

#include "../../Base/w_ModuleBase.h"
#include "../../DataObject/d_PCLFrame.h"
#include "../../DataObject/d_BytePacketStream.h"
#include "../../Base/macro.h"

#include <cfloat>
#include <cstddef>
#include <cstdint>
#include <vector>

constexpr int kNLINKBegin = 0x57;

namespace kai
{
	typedef struct
	{
		uint8_t m_byteArray[3];
	} NInt24;

	struct NLINK_FRAME
	{
		uint8_t m_header;
		int m_iB;
		uint8_t *m_pB = nullptr;

		void init(int nB)
		{
			DEL_ARRAY(m_pB);
			reset();

			if (nB <= 0)
			{
				nB = 256;
			}
			m_pB = new uint8_t[nB];
		}

		void reset(void)
		{
			m_header = 0;
			m_iB = 0;
		}
	};

	struct TOFSENSE_SENSOR
	{
		uint8_t m_header[2];
		uint8_t m_reserved0;
		uint8_t m_id;
		uint32_t m_systemTime;
		NInt24 m_distance;
		uint8_t m_distanceStatus;
		uint16_t m_signalStrength;
		uint8_t m_reserved1;
		uint8_t m_checkSum;
	};

	class w_TOFSense : public w_ModuleBase
	{
	public:
		w_TOFSense();
		~w_TOFSense() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual void console(void *pConsole) override;

		int32_t int24Value(uint8_t *pD);
		uint8_t verifyCheckSum(const uint8_t *data, size_t dataLength);

	private:
		bool readByte(uint8_t *pB);
		bool readCMD(void);
		void handleCMD(void);
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_TOFSense *>(pInstance))->update();
			return nullptr;
		}

	protected:
		d_PCLFrame *m_pPCLout = nullptr;
		Vector2f m_vRange = Vector2f(0, FLT_MAX);
		int m_nDiv = 1;
		float m_fovH = 360;
		vector<GEOMETRY_POINT> m_vPoints;

		d_BytePacketStream *m_pBpStreamin = nullptr;
		uint64_t m_tLastBpStreamIn = 0;
		vector<uint8_t> m_vBytesIn;
		size_t m_iByteIn = 0;
		NLINK_FRAME m_frame;
	};

}
#endif
