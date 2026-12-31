#ifndef OPENKAI_IO_W_SERIAL_PORT_H
#define OPENKAI_IO_W_SERIAL_PORT_H

#include "w_IOBase.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>

// The following two non-standard baudrates should have been defined by the system
// If not, just fallback to number
#ifndef B460800
#define B460800 460800
#endif

#ifndef B921600
#define B921600 921600
#endif

constexpr int kSerialBufferSize = 512;

namespace kai
{

	class w_SerialPort : public w_IOBase
	{
	public:
		w_SerialPort();
		~w_SerialPort() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual void console(void *pConsole) override;

		bool open(void) override;
		void close(void) override;
		void waitForWrite(uint64_t stamp, uint64_t generation);

		uint64_t openGeneration(void)
		{
			return bOpen() ? m_connectionGeneration.load() : 0;
		}

	private:
		void readPackets(void) override;
		void writePackets(void) override;
		bool writePending(void);
		bool setup(void);
		void closeConnection(uint64_t generation = 0);

	protected:
		BYTE_PACKET m_bpWrite;
		size_t m_iWrite = 0;
		uint64_t m_writeConnectionGeneration = 0;
		std::atomic<uint64_t> m_lastWritten{0};

		int m_fd = -1;
		string m_port = "";
		int m_baud = 115200;
		int m_dataBits = 8;
		int m_stopBits = 1;
		bool m_parity = false;
		bool m_hardwareControl = false;
		bool m_dropOnReconnect = false;
	};

}
#endif
