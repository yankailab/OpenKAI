// w_TCPServer.cpp
// Created on: August 8, 2016
// Author: yankai

#include "w_TCPServer.h"

namespace kai
{

	w_TCPServer::w_TCPServer()
	{
		m_lClient.clear();
	}

	w_TCPServer::~w_TCPServer()
	{
		if (m_socket >= 0)
		{
			close(m_socket);
		}

		for (auto itr = m_lClient.begin(); itr != m_lClient.end(); itr++)
		{
			delete static_cast<w_TCPClient *>(*itr);
		}

		m_lClient.clear();
	}

	bool w_TCPServer::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "port", m_listenPort);
		jKv(config, "nListen", m_nListen);
		jKv(config, "nSocket", m_nSocket);

		return true;
	}

	bool w_TCPServer::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		config["port"] = m_listenPort;
		config["nListen"] = m_nListen;
		config["nSocket"] = m_nSocket;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_TCPServer::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_TCPServer::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ModuleBase::console(pConsole);

		string msg = "Server port: " + i2str(m_listenPort);
		(static_cast<w_Console *>(pConsole))->addMsg(msg);

		for (auto itr = m_lClient.begin(); itr != m_lClient.end(); ++itr)
		{
			(static_cast<w_TCPClient *>(*itr))->console(pConsole);
		}
	}

	w_TCPClient *w_TCPServer::getFirstSocket(void)
	{
		OPENKAI_RETURN_IF(m_lClient.empty(), nullptr);

		return m_lClient.front();
	}

	bool w_TCPServer::setup(void)
	{
		OPENKAI_RETURN_IF(m_socket >= 0, true);

		// Create socket
		const int fd = socket(AF_INET, SOCK_STREAM, 0);
		IF_F(fd < 0);

		// Prepare the sockaddr_in structure
		m_serverAddr.sin_family = AF_INET;
		m_serverAddr.sin_addr.s_addr = INADDR_ANY;
		m_serverAddr.sin_port = htons(m_listenPort);

		int yes = 1;
		if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char *>(&yes),
		               sizeof(yes)) < 0 ||
		    bind(fd, reinterpret_cast<struct sockaddr *>(&m_serverAddr), sizeof(m_serverAddr)) <
		        0 ||
		    listen(fd, m_nListen) < 0)
		{
			close(fd);
			return false;
		}

		// Publish only a complete listener; update() retries failed setup attempts.
		m_socket = fd;
		return true;
	}

	void w_TCPServer::cleanupClient(void)
	{
		auto itr = m_lClient.begin();
		while (itr != m_lClient.end())
		{
			w_TCPClient *pClient = *itr;
			if (pClient->getIOStatus() != io_opened)
			{
				itr = m_lClient.erase(itr);
				delete pClient;
				LOG_I("Deleted disconnected socket");
			}
			else
			{
				itr++;
			}
		}
	}

	bool w_TCPServer::handler(void)
	{
		IF_F(!setup());

		int socketNew;
		struct sockaddr_in clientAddr;
		int addrLen = sizeof(struct sockaddr_in);

		while ((socketNew = accept(m_socket, reinterpret_cast<struct sockaddr *>(&clientAddr),
		                           reinterpret_cast<socklen_t *>(&addrLen))) >= 0)
		{
			cleanupClient();
			IF_CONT(m_lClient.size() >= m_nSocket);

			w_TCPClient *pClient = new w_TCPClient();
			IF_CONT(!pClient);

			// TODO:
			//  pClient->init(m_pKiss);
			//  struct sockaddr_in *pAddr = (struct sockaddr_in *)&clientAddr;
			//  pClient->m_strAddr = inet_ntoa(pAddr->sin_addr);
			//  pClient->m_socket = socketNew;
			//  pClient->m_bClient = false;
			//  pClient->setIOStatus(io_opened);

			if (!pClient->start())
			{
				delete pClient;
				continue;
			}

			m_lClient.push_back(pClient);
		}

		close(m_socket);
		m_socket = -1;
		return false;
	}

	void w_TCPServer::update(void)
	{
		while (m_pT->bRun())
		{
			if (!handler())
			{
				m_pT->sleepT(kNsPerSec);
			}
		}
	}

}
