/*
 * w_TCPServer.h
 *
 *  Created on: August 8, 2016
 *      Author: yankai
 */

#ifndef OPENKAI_IO_W_TCP_SERVER_H
#define OPENKAI_IO_W_TCP_SERVER_H

#include "../Base/w_ModuleBase.h"
#include "../IO/w_IOBase.h"
#include "w_TCPClient.h"

#define N_LISTEN 1
#define N_SOCKET 1

namespace kai
{

	class w_TCPServer : public w_ModuleBase
	{
	public:
		w_TCPServer();
		virtual ~w_TCPServer();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void);
		virtual void console(void *pConsole);
		w_TCPClient *getFirstSocket(void);

		bool setup(void);
		void cleanupClient(void);
		bool handler(void);
		virtual void update(void);
		static void *getUpdate(void *This)
		{
			((w_TCPServer *)This)->update();
			return NULL;
		}

	protected:
		uint16_t m_listenPort = 8888;
		int m_nListen = N_LISTEN;

		int m_socket = -1;
		struct sockaddr_in m_serverAddr{};
		list<w_TCPClient *> m_lClient;
		unsigned int m_nSocket = N_SOCKET;
	};

}
#endif
