// w_UDP.h
// Created on: June 16, 2016
// Author: yankai

#ifndef OPENKAI_IO_W_UDP_H
#define OPENKAI_IO_W_UDP_H

#include "w_IOBase.h"

#include <cstdint>
#include <mutex>
#include <string>

namespace kai
{

	class w_UDP : public w_IOBase
	{
	public:
		w_UDP();
		virtual ~w_UDP() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual void console(void *pConsole) override;

		bool open(void) override;
		void close(void) override;

	protected:
		void readPackets(void) override;
		void writePackets(void) override;

	private:
		void closeConnection(uint64_t generation = 0);

	protected:
		string m_addrRemote = "";
		uint16_t m_portRemote = 0;
		uint16_t m_portLocal = 0;
		bool m_bW2R = true; // write back to the client recevied from
		int m_bWbroadcast = 0;

		std::mutex m_remoteMutex;
		sockaddr_in m_sAddrLocal{};
		sockaddr_in m_sAddrRemote{};
		int m_socket = -1;
	};

}
#endif
