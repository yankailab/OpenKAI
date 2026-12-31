// w_TCPServer.h
// Created on: August 8, 2016
// Author: yankai

#ifndef OPENKAI_IO_W_TCP_SERVER_H
#define OPENKAI_IO_W_TCP_SERVER_H

#include "../Base/w_ModuleBase.h"
#include "../IO/w_IOBase.h"
#include "w_TCPClient.h"

#include <cstdint>
#include <list>

constexpr int kListenBacklog = 1;
constexpr int kSocketCount = 1;

namespace kai
{

	class w_TCPServer : public w_ModuleBase
	{
	public:
		w_TCPServer();
		virtual ~w_TCPServer() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void) override;
		virtual void console(void *pConsole) override;
		w_TCPClient *getFirstSocket(void);

		bool setup(void);
		void cleanupClient(void);
		bool handler(void);
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_TCPServer *>(pInstance))->update();
			return nullptr;
		}

	protected:
		uint16_t m_listenPort = 8888;
		int m_nListen = kListenBacklog;

		int m_socket = -1;
		struct sockaddr_in m_serverAddr{};
		std::list<w_TCPClient *> m_lClient;
		unsigned int m_nSocket = kSocketCount;
	};

}
#endif
