// w_IOBase.h
// Created on: June 16, 2016
// Author: yankai

#ifndef OPENKAI_IO_W_IO_BASE_H
#define OPENKAI_IO_W_IO_BASE_H

#include "../DataObject/d_BytePacketStream.h"

#include "../Base/w_ModuleBase.h"
#include "../UI/w_Console.h"

#include <atomic>
#include <cstdint>
#include <shared_mutex>
#include <string>

namespace kai
{

	enum IO_STATUS
	{
		io_unknown,
		io_closed,
		io_opened
	};

	class w_IOBase : public w_ModuleBase
	{
	public:
		w_IOBase();
		virtual ~w_IOBase() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual void console(void *pConsole) override;
		bool start(void) override;
		void pause(void) override;
		void resume(void) override;
		void stop(void) override;
		bool bRun(void) override;
		bool bRunning(void) override;
		bool bStopped(void) override;

		virtual bool open(void);
		virtual bool bOpen(void);
		virtual void close(void);

		virtual IO_STATUS getIOStatus(void);
		virtual void setIOStatus(IO_STATUS status);

	protected:
		w_Thread *getThread(const string &name) override;
		virtual void readPackets(void);
		virtual void writePackets(void);
		virtual void updateW(void);
		virtual void updateR(void);

	private:
		static void *getUpdateW(void *pThis)
		{
			static_cast<w_IOBase *>(pThis)->updateW();
			return nullptr;
		}

		static void *getUpdateR(void *pThis)
		{
			static_cast<w_IOBase *>(pThis)->updateR();
			return nullptr;
		}

	protected:
		// m_pT consumes d_BytePacketStreamIn; m_pTr publishes d_BytePacketStreamOut.
		w_Thread *m_pTr = nullptr;
		// Shared syscall locks permit concurrent read/write; open/close take exclusive locks.
		std::shared_mutex m_connectionMutex;
		std::atomic<uint64_t> m_connectionGeneration{0};

		// read from this and write it out to the device
		d_BytePacketStream *m_pBpStreamin = nullptr;
		// Use the last transmitted element timestamp as the cursor. Stream updates have a separate
		// timestamp.
		uint64_t m_tLastBpStreamIn = 0;

		d_BytePacketStream *m_pBpStreamout = nullptr; // read from device and put into this

		std::atomic<IO_STATUS> m_ioStatus{io_unknown};
	};

}
#endif
