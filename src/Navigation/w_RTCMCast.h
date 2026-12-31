// w_RTCMCast.h
// Created on: Jun 3, 2020
// Author: yankai

#ifndef OPENKAI_NAVIGATION_W_RTCM_CAST_H
#define OPENKAI_NAVIGATION_W_RTCM_CAST_H

#include "../Protocol/w_ProtocolBase.h"
#include "../Utility/utilEvent.h"
#include "../Base/macro.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

// 0 RTCM BEGIN 0xD3
// 1 Length H
// 2 Length L
// 3 Payload...
// 3-byte CRC24Q

constexpr int kRTCMBegin = 0xD3;
constexpr int kRTCMHdr = 3;
constexpr int kRTCMCRC = 3;
constexpr int kRTCMBufferSize = 1030;

namespace kai
{
	struct RTCM_MSG
	{
		void init(uint64_t ieSend = kNsPerSec, uint64_t tOut = kNsPerSec * 10)
		{
			m_msgID = 0;
			m_nPayload = 0;
			m_nB = 0;

			m_ieSend.init(ieSend);
			m_ieSend.reset();

			m_tOutRecv.setTout(tOut);
			m_tOutRecv.reStart(getTns());

			m_tLastRecv = 0;
			m_tLastSent = 0;
			m_tIntSec = -1;
			m_bSendOnceOnly = false;
			m_nRecv = 0;
		}

		bool input(uint8_t byte)
		{
			if (m_nB > 0)
			{
				m_pB[m_nB++] = byte;

				if (m_nB == 3)
				{
					m_nPayload = ((m_pB[1] & 0x03) << 8) | m_pB[2];
				}

				if (m_nB == m_nPayload + kRTCMHdr + kRTCMCRC)
				{
					// Message ID is first 12 bits of payload:
					// bits 0..7   = payload[0]
					// bits 8..11  = high 4 bits of payload[1]
					m_msgID = ((static_cast<uint16_t>(m_pB[3]) << 4) | (m_pB[4] >> 4)) & 0x0FFF;

					return true;
				}
			}
			else if (byte == kRTCMBegin)
			{
				m_pB[0] = byte;
				m_nB = 1;
				m_nPayload = 0;
			}

			return false;
		}

		bool operator==(const RTCM_MSG &message)
		{
			IF_F(m_msgID != message.m_msgID);
			IF_F(m_nPayload != message.m_nPayload);
			IF_F(m_nB != message.m_nB);

			for (int i = 0; i < m_nB; i++)
			{
				IF_F(m_pB[i] != message.m_pB[i]);
			}

			return true;
		}

		bool updateTo(const RTCM_MSG &message)
		{
			IF_F(m_msgID != message.m_msgID);

			m_nPayload = message.m_nPayload;
			m_nB = message.m_nB;
			memcpy(m_pB, message.m_pB, m_nB);

			return true;
		}

		string m_configKey;
		// rtcm msg data
		uint16_t m_msgID;
		uint16_t m_nPayload;
		uint16_t m_nB;
		uint8_t m_pB[kRTCMBufferSize];

		// control params
		INTERVAL_EVENT m_ieSend; // interval to send to clients
		TIME_OUT m_tOutRecv; // do not send after this timeout in receiving the msg
		uint64_t m_tLastRecv;
		uint64_t m_tLastSent;
		float m_tIntSec;
		bool m_bSendOnceOnly;
		int m_nRecv;
	};

	class w_RTCMCast : public w_ProtocolBase
	{
	public:
		w_RTCMCast(void);
		virtual ~w_RTCMCast() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;
		virtual void console(void *pConsole) override;

	protected:
		virtual void sendMsg(void);
		virtual bool readMsg(RTCM_MSG *pMsg);
		virtual void handleMsg(const RTCM_MSG &msg);

	private:
		void updateW(void);

		static void *getUpdateW(void *pInstance)
		{
			(static_cast<w_RTCMCast *>(pInstance))->updateW();
			return nullptr;
		}

		void updateR(void);

		static void *getUpdateR(void *pInstance)
		{
			(static_cast<w_RTCMCast *>(pInstance))->updateR();
			return nullptr;
		}

	protected:
		vector<RTCM_MSG> m_vMsg;
	};

}
#endif
