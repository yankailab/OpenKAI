#ifndef OpenKAI_src_Protocol__USR_CANET_H_
#define OpenKAI_src_Protocol__USR_CANET_H_

#include "../Base/w_ModuleBase.h"
#include "../DataObject/d_BytePacketStream.h"
#include "../DataObject/d_CANFrameStream.h"
#include <atomic>

#define CANET_BUF_N 13

namespace kai
{

	class _USR_CANET : public w_ModuleBase
	{
	public:
		_USR_CANET();
		~_USR_CANET() override;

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
		static void *getUpdateW(void *This)
		{
			((_USR_CANET *)This)->updateW();
			return NULL;
		}

		void updateR(void);
		static void *getUpdateR(void *This)
		{
			((_USR_CANET *)This)->updateR();
			return NULL;
		}

	protected:
		w_Thread *m_pTr = nullptr;
		d_CANFrameStream *m_pCANframein = nullptr;
		uint64_t m_tLastCANframeIn = 0;
		d_CANFrameStream *m_pCANframeout = nullptr;
		uint64_t m_tLastCANframeOut = 0;

		d_BytePacketStream *m_pBpStreamin = nullptr;
		uint64_t m_tLastBpStreamIn = 0;
		d_BytePacketStream *m_pBpStreamout = nullptr;
		vector<uint8_t> m_vFrameBytes;
		uint64_t m_readConnectionGeneration = 0;
		std::atomic<uint64_t> m_nFrameRecv{0};
	};

}
#endif
