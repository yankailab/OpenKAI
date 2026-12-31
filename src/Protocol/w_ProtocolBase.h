#ifndef OPENKAI_PROTOCOL_W_PROTOCOL_BASE_H
#define OPENKAI_PROTOCOL_W_PROTOCOL_BASE_H

#include "../Base/w_ModuleBase.h"
#include "../DataObject/d_BytePacketStream.h"
#include "../UI/w_Console.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// 0 PROTOCOL_BEGIN
// 1 COMMAND
// 2 PAYLOAD LENGTH H
// 3 PAYLOAD LENGTH L
// 4 Payload...

constexpr int kPBBegin = 0xFE;
constexpr int kPBHeaderSize = 4;
constexpr int kPBBufferSize = 2000;

namespace kai
{
	struct PROTOCOL_CMD
	{
		void clear(void)
		{
			m_cmd = 0;
			m_nPayload = 0;
			m_iB = 0;
		}

		bool input(uint8_t byte)
		{
			if (m_cmd != 0)
			{
				m_pB[m_iB++] = byte;

				if (m_iB == 4)
				{
					m_nPayload = *(reinterpret_cast<uint16_t *>(&m_pB[2]));
					// m_nPayload = unpackInt16(&m_pB[2], false);
				}

				if (m_iB == m_nPayload + kPBHeaderSize)
				{
					m_cmd = m_pB[1];
					return true;
				}
			}
			else if (byte == kPBBegin)
			{
				m_cmd = byte;
				m_pB[0] = byte;
				m_iB = 1;
				m_nPayload = 0;
			}

			return false;
		}

		uint8_t m_cmd;
		uint16_t m_nPayload;
		uint16_t m_iB;
		uint8_t m_pB[kPBBufferSize];
	};

	class w_ProtocolBase : public w_ModuleBase
	{
	public:
		w_ProtocolBase();
		~w_ProtocolBase() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;
		virtual void console(void *pConsole) override;

	protected:
		virtual void send(void);
		bool readByte(uint8_t *pB);
		virtual bool readCMD(PROTOCOL_CMD *pCmd);
		virtual void handleCMD(const PROTOCOL_CMD &cmd);

	private:
		void updateW(void);

		static void *getUpdateW(void *pInstance)
		{
			(static_cast<w_ProtocolBase *>(pInstance))->updateW();
			return nullptr;
		}

		void updateR(void);

		static void *getUpdateR(void *pInstance)
		{
			(static_cast<w_ProtocolBase *>(pInstance))->updateR();
			return nullptr;
		}

	protected:
		w_Thread *m_pTr = nullptr;
		d_BytePacketStream *m_pBpStreamin = nullptr;
		uint64_t m_tLastBpStreamIn = 0;
		d_BytePacketStream *m_pBpStreamout = nullptr;
		uint64_t m_nCMDrecv = 0;

		// Keep unread bytes when a packet contains multiple protocol frames.
		vector<BYTE_PACKET> m_vPacketIn;
		size_t m_iPacketIn = 0;
		size_t m_iByteIn = 0;
	};

}
#endif
