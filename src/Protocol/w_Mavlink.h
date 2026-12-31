#ifndef OPENKAI_PROTOCOL_W_MAVLINK_H
#define OPENKAI_PROTOCOL_W_MAVLINK_H

#include "../DataObject/d_MavlinkStream.h"
#include "../DataObject/d_BytePacketStream.h"

#include "../Base/w_ModuleBase.h"
#include "../UI/w_Console.h"

#include <atomic>
#include <mutex>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace kai
{
	class w_Mavlink : public w_ModuleBase
	{
	public:
		w_Mavlink();
		~w_Mavlink() override;

		virtual bool loadConfig(void) override;
		virtual bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;
		virtual void console(void *pConsole) override;

	protected:
		bool readMessage(mavlink_message_t *pMsg);

	private:
		void updateW(void);

		static void *getUpdateW(void *pInstance)
		{
			(static_cast<w_Mavlink *>(pInstance))->updateW();
			return nullptr;
		}

		void updateR(void);

		static void *getUpdateR(void *pInstance)
		{
			(static_cast<w_Mavlink *>(pInstance))->updateR();
			return nullptr;
		}

	protected:
		// d_MavlinkStream is duplexed so we only need one for both in and out
		d_MavlinkStream *m_pMavStreamout = nullptr;
		uint64_t m_tLastMavStreamIn = 0; // tStamp for getting encoded messages and send them to IO
		w_Thread *m_pTr = nullptr; // Receive/decode worker; m_pT sends queued messages.

		d_BytePacketStream *m_pBpStreamin = nullptr; // StreamIn: byte packets received from IO
		uint64_t m_tLastBpStreamIn = 0;
		vector<BYTE_PACKET> m_vPacketIn;
		size_t m_iPacketIn = 0;
		size_t m_iByteIn = 0;
		uint8_t m_iMavComm = MAVLINK_COMM_0; // Mavlink decode channel index
		mavlink_status_t m_status{};
		std::atomic<uint16_t> m_nDroppedPackets{0};

		d_BytePacketStream *m_pBpStreamout = nullptr; // StreamOut: byte packets to be written to IO

		// device filter
		uint8_t m_devSysID = 0;
		uint8_t m_devComID = 0;
	};

}
#endif
