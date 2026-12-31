/*
 * _TCPserver.h
 *
 *  Created on: August 8, 2016
 *      Author: yankai
 */

#ifndef OpenKAI_src_IO__TCPserver_H_
#define OpenKAI_src_IO__TCPserver_H_

#include "../Base/w_ModuleBase.h"
#include "../IO/w_IOBase.h"
#include "_TCPclient.h"

#define N_LISTEN 1
#define N_SOCKET 1

namespace kai
{

	class _TCPserver : public w_ModuleBase
	{
	public:
		_TCPserver();
		virtual ~_TCPserver();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void);
		virtual void console(void *pConsole);
		_TCPclient *getFirstSocket(void);

		bool setup(void);
		void cleanupClient(void);
		bool handler(void);
		virtual void update(void);
		static void *getUpdate(void *This)
		{
			((_TCPserver *)This)->update();
			return NULL;
		}

	protected:
		uint16_t m_listenPort = 8888;
		int m_nListen = N_LISTEN;

		int m_socket = -1;
		struct sockaddr_in m_serverAddr{};
		list<_TCPclient *> m_lClient;
		unsigned int m_nSocket = N_SOCKET;
	};

}
#endif
