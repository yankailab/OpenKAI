#ifndef OPENKAI_PROTOCOL_W_S_BUS_H
#define OPENKAI_PROTOCOL_W_S_BUS_H

#include "w_ProtocolBase.h"
#include "../Utility/RC.h"
#include "../Base/macro.h"

#include <cstdint>

// SBus definition
constexpr int kSBusHeader = 0x0F;
constexpr int kSBusFooter = 0x00;
constexpr int kSBusFooter2 = 0x04;
constexpr int kSBusCh17 = 0x01;
constexpr int kSBusCh18 = 0x02;
constexpr int kSBusLostFrame = 0x04;
constexpr int kSBusFailsafe = 0x08;
constexpr int kSBusChannels = 16;

constexpr int kSBusBufferSize = 35;

namespace kai
{
	struct SBUS_FRAME
	{
		void clear(void)
		{
			m_iB = 0;

			m_flag = 0;
			m_bLostFrame = false;
			m_bFailSafe = false;
			m_bCh17 = false;
			m_bCh18 = false;
			m_tLastRecv = 0;
		}

		bool input(uint8_t byte)
		{
			if (m_iB > 0)
			{
				m_pB[m_iB++] = byte;
				OPENKAI_RETURN_IF(m_iB == m_nBframe, true);
			}
			else if (byte == kSBusHeader)
			{
				m_pB[0] = byte;
				m_iB = 1;
			}

			return false;
		}

		bool bChecksum(void)
		{
			// uint8_t cs = checksum(&m_pB[1], 33);
			uint8_t cs = 0;
			for (int i = 1; i < 33; i++)
			{
				cs ^= m_pB[i];
			}

			return (m_pB[m_nBframe - 1] == cs);
		}

		bool bFailSafe(void)
		{
			OPENKAI_RETURN_IF(m_bFailSafe, true);

			const uint64_t nowNs = getTns();
			IF_F(nowNs <= m_tLastRecv);
			OPENKAI_RETURN_IF(nowNs - m_tLastRecv > m_timeOutNsec, true);

			return false;
		}

		void decodeRaw(void)
		{
			m_pRC[0].set(static_cast<uint16_t>((m_pB[1] | (m_pB[2] << 8)) & 0x07FF));
			m_pRC[1].set(static_cast<uint16_t>(((m_pB[2] >> 3) | (m_pB[3] << 5)) & 0x07FF));
			m_pRC[2].set(static_cast<uint16_t>(((m_pB[3] >> 6) | (m_pB[4] << 2) |
			                                    (m_pB[5] << 10)) & 0x07FF));
			m_pRC[3].set(static_cast<uint16_t>(((m_pB[5] >> 1) | (m_pB[6] << 7)) & 0x07FF));
			m_pRC[4].set(static_cast<uint16_t>(((m_pB[6] >> 4) | (m_pB[7] << 4)) & 0x07FF));
			m_pRC[5].set(static_cast<uint16_t>(((m_pB[7] >> 7) | (m_pB[8] << 1) |
			                                    (m_pB[9] << 9)) & 0x07FF));
			m_pRC[6].set(static_cast<uint16_t>(((m_pB[9] >> 2) | (m_pB[10] << 6)) & 0x07FF));
			m_pRC[7].set(static_cast<uint16_t>(((m_pB[10] >> 5) | (m_pB[11] << 3)) & 0x07FF));
			m_pRC[8].set(static_cast<uint16_t>((m_pB[12] | (m_pB[13] << 8)) & 0x07FF));
			m_pRC[9].set(static_cast<uint16_t>(((m_pB[13] >> 3) | (m_pB[14] << 5)) & 0x07FF));
			m_pRC[10].set(static_cast<uint16_t>(
			    ((m_pB[14] >> 6) | (m_pB[15] << 2) | (m_pB[16] << 10)) & 0x07FF));
			m_pRC[11].set(static_cast<uint16_t>(((m_pB[16] >> 1) | (m_pB[17] << 7)) & 0x07FF));
			m_pRC[12].set(static_cast<uint16_t>(((m_pB[17] >> 4) | (m_pB[18] << 4)) & 0x07FF));
			m_pRC[13].set(static_cast<uint16_t>(
			    ((m_pB[18] >> 7) | (m_pB[19] << 1) | (m_pB[20] << 9)) & 0x07FF));
			m_pRC[14].set(static_cast<uint16_t>(((m_pB[20] >> 2) | (m_pB[21] << 6)) & 0x07FF));
			m_pRC[15].set(static_cast<uint16_t>(((m_pB[21] >> 5) | (m_pB[22] << 3)) & 0x07FF));

			m_bLostFrame = m_pB[23] & kSBusLostFrame;
			m_bFailSafe = m_pB[23] & kSBusFailsafe;
		}

		void decode(void)
		{
			for (int i = 0; i < 16; i++)
			{
				const int offset = i * 2;
				m_pRC[i].set(static_cast<uint16_t>(m_pB[offset + 1] << 8 | m_pB[offset + 2]));
			}

			m_flag = m_pB[kSBusBufferSize - 2];
		}

		void encodeRaw(void)
		{
			m_pB[0] = kSBusHeader;
			m_pB[1] = static_cast<uint8_t>((m_pRC[0].raw() & 0x07FF));
			m_pB[2] = static_cast<uint8_t>((m_pRC[0].raw() & 0x07FF) >> 8 |
			                               (m_pRC[1].raw() & 0x07FF) << 3);
			m_pB[3] = static_cast<uint8_t>((m_pRC[1].raw() & 0x07FF) >> 5 |
			                               (m_pRC[2].raw() & 0x07FF) << 6);
			m_pB[4] = static_cast<uint8_t>((m_pRC[2].raw() & 0x07FF) >> 2);
			m_pB[5] = static_cast<uint8_t>((m_pRC[2].raw() & 0x07FF) >> 10 |
			                               (m_pRC[3].raw() & 0x07FF) << 1);
			m_pB[6] = static_cast<uint8_t>((m_pRC[3].raw() & 0x07FF) >> 7 |
			                               (m_pRC[4].raw() & 0x07FF) << 4);
			m_pB[7] = static_cast<uint8_t>((m_pRC[4].raw() & 0x07FF) >> 4 |
			                               (m_pRC[5].raw() & 0x07FF) << 7);
			m_pB[8] = static_cast<uint8_t>((m_pRC[5].raw() & 0x07FF) >> 1);
			m_pB[9] = static_cast<uint8_t>((m_pRC[5].raw() & 0x07FF) >> 9 |
			                               (m_pRC[6].raw() & 0x07FF) << 2);
			m_pB[10] = static_cast<uint8_t>((m_pRC[6].raw() & 0x07FF) >> 6 |
			                                (m_pRC[7].raw() & 0x07FF) << 5);
			m_pB[11] = static_cast<uint8_t>((m_pRC[7].raw() & 0x07FF) >> 3);
			m_pB[12] = static_cast<uint8_t>((m_pRC[8].raw() & 0x07FF));
			m_pB[13] = static_cast<uint8_t>((m_pRC[8].raw() & 0x07FF) >> 8 |
			                                (m_pRC[9].raw() & 0x07FF) << 3);
			m_pB[14] = static_cast<uint8_t>((m_pRC[9].raw() & 0x07FF) >> 5 |
			                                (m_pRC[10].raw() & 0x07FF) << 6);
			m_pB[15] = static_cast<uint8_t>((m_pRC[10].raw() & 0x07FF) >> 2);
			m_pB[16] = static_cast<uint8_t>((m_pRC[10].raw() & 0x07FF) >> 10 |
			                                (m_pRC[11].raw() & 0x07FF) << 1);
			m_pB[17] = static_cast<uint8_t>((m_pRC[11].raw() & 0x07FF) >> 7 |
			                                (m_pRC[12].raw() & 0x07FF) << 4);
			m_pB[18] = static_cast<uint8_t>((m_pRC[12].raw() & 0x07FF) >> 4 |
			                                (m_pRC[13].raw() & 0x07FF) << 7);
			m_pB[19] = static_cast<uint8_t>((m_pRC[13].raw() & 0x07FF) >> 1);
			m_pB[20] = static_cast<uint8_t>((m_pRC[13].raw() & 0x07FF) >> 9 |
			                                (m_pRC[14].raw() & 0x07FF) << 2);
			m_pB[21] = static_cast<uint8_t>((m_pRC[14].raw() & 0x07FF) >> 6 |
			                                (m_pRC[15].raw() & 0x07FF) << 5);
			m_pB[22] = static_cast<uint8_t>((m_pRC[15].raw() & 0x07FF) >> 3);
			m_pB[23] = 0x00 | (m_bCh17 * kSBusCh17) | (m_bCh18 * kSBusCh18) |
			           (m_bFailSafe * kSBusFailsafe) | (m_bLostFrame * kSBusLostFrame);
			m_pB[24] = kSBusFooter;
		}

		void encode(void)
		{
			for (int i = 0; i < 16; i++)
			{
				int offset = i * 2;
				m_pB[offset + 1] = static_cast<uint8_t>(m_pRC[i].raw() >> 8);
				m_pB[offset + 2] = static_cast<uint8_t>(m_pRC[i].raw() & 0x00FF);
			}

			m_pB[34] = checksum(&m_pB[1], 33);
		}

		int m_iB;
		int m_nBframe = kSBusBufferSize;
		uint8_t m_pB[kSBusBufferSize];

		uint8_t m_flag;
		bool m_bLostFrame;
		bool m_bFailSafe;
		bool m_bCh17;
		bool m_bCh18;
		RC_CHANNEL m_pRC[kSBusChannels];
		uint64_t m_timeOutNsec = kNsPerSec;
		uint64_t m_tLastRecv;
	};

	class w_SBus : public w_ProtocolBase
	{
	public:
		w_SBus();
		~w_SBus() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;
		virtual void console(void *pConsole) override;

		uint16_t raw(int iChan);
		float channelValue(int iChan);

	protected:
		virtual void send(void) override;
		virtual bool readSbus(SBUS_FRAME *pF);

	private:
		void updateW(void);

		static void *getUpdateW(void *pInstance)
		{
			(static_cast<w_SBus *>(pInstance))->updateW();
			return nullptr;
		}

		void updateR(void);

		static void *getUpdateR(void *pInstance)
		{
			(static_cast<w_SBus *>(pInstance))->updateR();
			return nullptr;
		}

	protected:
		bool m_bSender = false;
		bool m_bRawSbus = true;

		SBUS_FRAME m_frame;
	};

}
#endif
