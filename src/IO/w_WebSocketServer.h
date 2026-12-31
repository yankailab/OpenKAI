// w_WebSocketServer.h
// Created on: Nov. 8, 2024
// Author: yankai

#ifndef OPENKAI_IO_W_WEB_SOCKET_SERVER_H
#define OPENKAI_IO_W_WEB_SOCKET_SERVER_H

#include "w_WebSocket.h"

#include <memory>
#include <mutex>
#include <cstdint>
#include <string>
#include <vector>

namespace kai
{
	struct WSClient
	{
		~WSClient()
		{
			delete m_pWS;
		}

		w_WebSocket *m_pWS = nullptr;
		// Accepted connections own transient configuration, outside the launch document.
		std::shared_ptr<JsonCfg> m_pJcfg;
		uint64_t m_wsConn = 0;
		uint64_t m_tLastBpStreamIn = 0;
	};

	enum WSSOCKET_MODE
	{
		wsSocket_bin = 0,
		wsSocket_bin_bcast = 1,
		wsSocket_txt = 2,
		wsSocket_txt_bcast = 3,
	};

	class w_WebSocketServer : public w_IOBase
	{
	public:
		w_WebSocketServer();
		virtual ~w_WebSocketServer() override;

		bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		bool link(InstanceMgr *pM) override;
		bool start(void) override;
		void pause(void) override;
		void resume(void) override;
		void stop(void) override;
		virtual void console(void *pConsole) override;

		int nClient(void);
		w_WebSocket *getClient(int idx);

	private:
		struct Backend;
		bool sendPacket(uint64_t client, const BYTE_PACKET &bp);
		bool sendClient(uint64_t client, const BYTE_PACKET &bp, bool binary);
		void cbOpen(uint64_t client, const string &addr, const string &port);
		void cbClose(uint64_t client);
		bool cbMessage(uint64_t client, const unsigned char *msg, uint64_t size, int type);

		std::shared_ptr<WSClient> findWSClient(uint64_t wsCli);
		void updateW(void) override;
		void updateR(void) override;

	protected:
		InstanceMgr *m_pM = nullptr;
		vector<std::shared_ptr<WSClient>> m_vClient;
		std::mutex m_clientMutex;
		int m_nClientMax = 128;
		WSSOCKET_MODE m_wsMode = wsSocket_txt_bcast;
		// Merge complete client messages into the server input stream.
		bool m_bReadAllClients = false;

		string m_host = "localhost";
		uint16_t m_port = 8080;
		uint32_t m_tOutMs = 1000;

		std::mutex m_readMutex;
		bool m_bReadPaused = false;
		bool m_bStopping = true;
		std::mutex m_backendMutex;
		std::shared_ptr<Backend> m_backend;
	};

}
#endif
