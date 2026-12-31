// w_TCPClient.h
// Created on: August 8, 2016
// Author: yankai

#ifndef OPENKAI_IO_W_TCP_CLIENT_H
#define OPENKAI_IO_W_TCP_CLIENT_H

#include "w_IOBase.h"

#include <cstddef>
#include <cstdint>
#include <string>

constexpr int kTCPBufferSize = 512;

namespace kai
{

	class w_TCPClient : public w_IOBase
	{
	public:
		w_TCPClient();
		virtual ~w_TCPClient() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual void console(void *pConsole) override;

		bool open(void) override;
		void close(void) override;

	private:
		void readPackets(void) override;
		void writePackets(void) override;
		bool writePending(void);
		void closeConnection(uint64_t generation = 0);

	protected:
		BYTE_PACKET m_bpWrite;
		size_t m_iWrite = 0;
		uint64_t m_writeConnectionGeneration = 0;

		string m_strAddr = "";
		uint16_t m_port = 0;

		bool m_bClient = true;
		int m_socket = -1;
	};

}
#endif
