#ifndef OPENKAI_PROTOCOL_W_X_BEE_H
#define OPENKAI_PROTOCOL_W_X_BEE_H

#include "w_ProtocolBase.h"
#include "../Utility/util.h"
#include "../Base/macro.h"

#include <cstdint>
#include <cstring>
#include <string>

constexpr int kXBDelim = 0x7E;
constexpr int kXBFrameSize = 128;
constexpr int kXBPayloadSize = 49;
constexpr int kXBBroadcastAddress = 0x000000000000FFFF;

namespace kai
{
	struct XBFrameTransitRequest
	{
		bool encode(uint8_t *pD, int nD)
		{
			IF_F(nD > kXBPayloadSize);
			NULL_F(pD);

			// copy data
			memcpy(m_pD, pD, nD);
			m_nD = nD;
			m_length = 14 + m_nD;
			m_nF = m_length + 4;

			// Header
			m_pF[0] = kXBDelim;
			m_pF[1] = m_length >> 8;
			m_pF[2] = m_length & 0xFF;

			// Transimit request
			m_pF[3] = m_fType;
			m_pF[4] = m_fID;
			*(reinterpret_cast<uint64_t *>(&m_pF[5])) = swapUint64(m_destAddr);
			*(reinterpret_cast<uint16_t *>(&m_pF[13])) = swapUint16(m_destAddr16);
			m_pF[15] = m_brRadius;
			m_pF[16] = m_options;
			memcpy(&m_pF[17], m_pD, m_nD);
			m_pF[17 + m_nD] = checksum(&m_pF[3], m_length);

			return true;
		}

		// buffer
		uint8_t m_pF[kXBFrameSize];
		uint16_t m_nF;

		// header
		uint16_t m_length;

		// API ID
		uint8_t m_fType = 0x10;
		uint8_t m_fID = 1;
		uint64_t m_destAddr = kXBBroadcastAddress; // Broadcast address
		uint16_t m_destAddr16 = 0xFFFE;
		uint8_t m_brRadius = 0;
		uint8_t m_options = 0;
		uint8_t m_pD[kXBPayloadSize];
		uint8_t m_nD;
	};

	struct XBFrameReceivePacket
	{
		bool decode(uint8_t *pB, int nB)
		{
			IF_F(nB > kXBPayloadSize);
			NULL_F(pB);

			// Header
			m_length = (pB[1] << 8) | pB[2];
			IF_F(m_length + 4 > nB);

			// Receive Packet
			IF_F(pB[3] != m_fType);
			m_srcAddr = swapUint64(*(reinterpret_cast<uint64_t *>(&pB[4])));
			m_srcAddr16 = swapUint16(*(reinterpret_cast<uint16_t *>(&pB[12])));
			m_options = pB[14];
			m_nD = m_length - 12;
			memcpy(m_pD, &pB[15], m_nD);

			const uint8_t expectedChecksum = checksum(&pB[3], m_length);
			IF_F(pB[m_length + 3] != expectedChecksum);

			return true;
		}

		// header
		uint16_t m_length;

		// API ID
		uint8_t m_fType = 0x90;
		uint64_t m_srcAddr = 0x000000000000FFFF;
		uint16_t m_srcAddr16 = 0xFFFE;
		uint8_t m_options = 0;
		uint8_t m_pD[kXBPayloadSize];
		uint8_t m_nD;
	};

	struct XBFrame
	{
		void clear(void)
		{
			m_length = 0;
			m_iB = 0;
		}

		bool input(uint8_t byte)
		{
			if (m_iB > 0)
			{
				m_pB[m_iB++] = byte;

				if (m_iB == 3)
				{
					m_length = (m_pB[1] << 8) | m_pB[2];
				}

				OPENKAI_RETURN_IF(m_iB == m_length + 4, true);
			}
			else if (byte == kXBDelim)
			{
				m_pB[0] = byte;
				m_iB = 1;
				m_length = 0;
			}

			return false;
		}

		int m_length;
		int m_iB;
		uint8_t m_pB[kXBFrameSize];
	};

	typedef void (*CbXBeeReceivePacket)(void *pInst, XBFrameReceivePacket packet);

	struct XBCallbackReceivePacket
	{
		void set(CbXBeeReceivePacket pCb, void *pPinst)
		{
			m_pCb = pCb;
			m_pInst = pPinst;
		}

		bool bValid(void)
		{
			return (m_pCb && m_pInst) ? true : false;
		}

		void call(XBFrameReceivePacket frame)
		{
			if (!bValid())
			{
				return;
			}

			m_pCb(m_pInst, frame);
		}

		CbXBeeReceivePacket m_pCb = nullptr;
		void *m_pInst = nullptr;
	};

	class w_XBee : public w_ProtocolBase
	{
	public:
		w_XBee();
		~w_XBee() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;
		virtual void console(void *pConsole) override;

		virtual uint64_t getMyAddr(void);
		virtual uint64_t getAddr(const string &sAddr);
		virtual bool setCbReceivePacket(CbXBeeReceivePacket pCb, void *pInst);
		virtual void send(const string &dest, uint8_t *pB, int nB);
		virtual void send(uint64_t dest, uint8_t *pB, int nB);

	protected:
		virtual void updateMesh(void);
		virtual bool readFrame(XBFrame *pF);
		virtual void handleFrame(XBFrame *pF);

	private:
		void updateW(void);

		static void *getUpdateW(void *pInstance)
		{
			(static_cast<w_XBee *>(pInstance))->updateW();
			return nullptr;
		}

		void updateR(void);

		static void *getUpdateR(void *pInstance)
		{
			(static_cast<w_XBee *>(pInstance))->updateR();
			return nullptr;
		}

	protected:
		uint64_t m_myAddr = 0;

		XBCallbackReceivePacket m_cbReceivePacket;
	};

}
#endif
