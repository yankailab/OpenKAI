#ifndef OPENKAI_PROTOCOL_W_USRCANET_H
#define OPENKAI_PROTOCOL_W_USRCANET_H

#include "../Base/w_ModuleBase.h"
#include "../DataObject/d_BytePacketStream.h"
#include "../DataObject/d_CANFrameStream.h"

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

constexpr int kCANETBufferSize = 13;

namespace kai
{

	class w_USRCANET : public w_ModuleBase
	{
	public:
		w_USRCANET();
		~w_USRCANET() override;

		bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		bool link(InstanceMgr *pM) override;
		bool start(void) override;
		bool check(void) override;
		void console(void *pConsole) override;

		bool bRun(void) override;
		bool bRunning(void) override;
		bool bStopped(void) override;
		void pause(void) override;
		void resume(void) override;
		void stop(void) override;

		virtual bool open(void);
		virtual bool bOpen(void);
		virtual void close(void);

		virtual bool sendFrame(void);
		virtual bool readFrame(void);

	protected:
		w_Thread *getThread(const string &name) override;

	private:
		void updateW(void);

		static void *getUpdateW(void *pInstance)
		{
			(static_cast<w_USRCANET *>(pInstance))->updateW();
			return nullptr;
		}

		void updateR(void);

		static void *getUpdateR(void *pInstance)
		{
			(static_cast<w_USRCANET *>(pInstance))->updateR();
			return nullptr;
		}

	protected:
		w_Thread *m_pTr = nullptr;
		d_CANFrameStream *m_pCANFramein = nullptr;
		uint64_t m_tLastCANFrameIn = 0;
		d_CANFrameStream *m_pCANFrameout = nullptr;
		uint64_t m_tLastCANFrameOut = 0;

		d_BytePacketStream *m_pBpStreamin = nullptr;
		uint64_t m_tLastBpStreamIn = 0;
		d_BytePacketStream *m_pBpStreamout = nullptr;
		vector<uint8_t> m_vFrameBytes;
		uint64_t m_readConnectionGeneration = 0;
		std::atomic<uint64_t> m_nFrameRecv{0};
	};

}
#endif
