// w_WebSocketServer.cpp
// Created on: August 8, 2016
// Author: yankai

// Include Boost before ncurses defines macros used in the networking headers.
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/post.hpp>
#include <boost/asio/steady_timer.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/websocket.hpp>

#include "w_WebSocketServer.h"

#include <future>
#include <unordered_map>

namespace kai
{
	namespace net = boost::asio;
	namespace beast = boost::beast;
	namespace websocket = beast::websocket;
	using Tcp = net::ip::tcp;

	template <class Session>
	static void completeWrite(const std::shared_ptr<Session> &self,
	                          const std::shared_ptr<std::promise<bool>> &result,
	                          const beast::error_code &error)
	{
		self->m_writeTimeout.cancel();
		if (self->m_pending == result)
		{
			result->set_value(!error);
			self->m_pending.reset();
		}
		if (error)
		{
			self->close();
		}
	}

	template <class Backend>
	static void startSession(Backend &backend, Tcp::socket &socket)
	{
		const uint64_t id = ++backend.m_nextClient;
		auto session = std::make_shared<typename Backend::Session>(backend, id, std::move(socket));
		backend.m_sessions.emplace(id, session);
		session->accept();
	}

	template <class Backend>
	static void sendToClient(Backend *pBackend, uint64_t client, vector<uint8_t> &bytes,
	                         bool binary, const std::shared_ptr<std::promise<bool>> &result)
	{
		auto session = pBackend->m_sessions.find(client);
		if (session == pBackend->m_sessions.end())
		{
			result->set_value(false);
		}
		else
		{
			session->second->send(std::move(bytes), binary, result);
		}
	}

	// All socket operations run on the read worker. The write worker waits for
	// completion without blocking receives, and can stop during a stalled send.
	struct w_WebSocketServer::Backend
	{
		struct Session;
		explicit Backend(w_WebSocketServer &server) : m_owner(server)
		{
		}

		struct Session : std::enable_shared_from_this<Session>
		{
			Session(Backend &server, uint64_t client, Tcp::socket stream)
			    : m_backend(server), m_id(client), m_socket(std::move(stream)),
			      m_writeTimeout(server.m_io)
			{
			}

			void close(void)
			{
				if (m_closed)
				{
					return;
				}
				m_closed = true;
				beast::error_code ignored;
				m_writeTimeout.cancel();
				m_socket.next_layer().socket().close(ignored);
				if (m_pending)
				{
					m_pending->set_value(false);
					m_pending.reset();
				}
				m_backend.m_owner.cbClose(m_id);
				m_backend.m_sessions.erase(m_id);
			}

			void accept(void)
			{
				m_socket.set_option(
				    websocket::stream_base::timeout::suggested(beast::role_type::server));
				m_socket.read_message_max(64 * 1024 * 1024);
				m_socket.async_accept(
				    [self = shared_from_this()](beast::error_code error)
				    {
					    if (error)
					    {
						    return self->close();
					    }
					    beast::error_code endpointError;
					    const auto endpoint =
					        self->m_socket.next_layer().socket().remote_endpoint(endpointError);
					    if (endpointError)
					    {
						    return self->close();
					    }
					    self->m_backend.m_owner.cbOpen(self->m_id, endpoint.address().to_string(),
					        std::to_string(endpoint.port()));
					    self->read();
				    });
			}

			void read(void)
			{
				m_socket.async_read(m_input,
				                    [self = shared_from_this()](beast::error_code error, size_t)
				                    {
					                    if (error)
					                    {
						                    return self->close();
					                    }
					                    self->deliver();
				                    });
			}

			void deliver(void)
			{
				if (m_closed)
				{
					return;
				}
				const auto bytes = m_input.data();
				if (!m_backend.m_owner.cbMessage(m_id,
				        static_cast<const unsigned char *>(bytes.data()), bytes.size(),
				        m_socket.got_text() ? 1 : 2))
				{
					// Keep one complete message per paused client without blocking the
					// event loop that owns accepts, write completions and timeouts.
					m_waitingRead = true;
					return;
				}
				m_waitingRead = false;
				m_input.consume(m_input.size());
				read();
			}

			void send(vector<uint8_t> bytes, bool binary,
			          std::shared_ptr<std::promise<bool>> result)
			{
				if (m_closed || m_pending)
				{
					result->set_value(false);
					return;
				}
				m_output = std::move(bytes);
				m_pending = result;
				m_socket.binary(binary);
				if (m_backend.m_owner.m_tOutMs > 0)
				{
					m_writeTimeout.expires_after(
					    std::chrono::milliseconds(m_backend.m_owner.m_tOutMs));
					m_writeTimeout.async_wait(
					    [self = shared_from_this(), result](beast::error_code error)
					    {
						    if (!error && self->m_pending == result)
						    {
							    self->close();
						    }
					    });
				}
				m_socket.async_write(
				    net::buffer(m_output),
				    [self = shared_from_this(), result](beast::error_code error, size_t)
				    {
					    completeWrite(self, result, error);
				    });
			}

			Backend &m_backend;
			const uint64_t m_id;
			websocket::stream<beast::tcp_stream, false> m_socket;
			beast::flat_buffer m_input;
			net::steady_timer m_writeTimeout;
			vector<uint8_t> m_output;
			std::shared_ptr<std::promise<bool>> m_pending;
			bool m_closed = false;
			bool m_waitingRead = false;
		};

		bool open(string &error)
		{
			try
			{
				Tcp::resolver resolver(m_io);
				const auto endpoints = resolver.resolve(
				    m_owner.m_host, std::to_string(m_owner.m_port), Tcp::resolver::passive);
				beast::error_code failure;
				for (const auto &entry : endpoints)
				{
					const auto endpoint = entry.endpoint();
					m_listener.open(endpoint.protocol(), failure);
					if (!failure)
					{
						m_listener.set_option(Tcp::acceptor::reuse_address(true), failure);
					}
					if (!failure)
					{
						m_listener.bind(endpoint, failure);
					}
					if (!failure)
					{
						m_listener.listen(net::socket_base::max_listen_connections, failure);
					}
					if (!failure)
					{
						accept();
						return true;
					}
					beast::error_code ignored;
					m_listener.close(ignored);
				}
				error = failure.message();
			}
			catch (const std::exception &exception)
			{
				error = exception.what();
			}
			return false;
		}

		void accept(void)
		{
			m_listener.async_accept(
			    [this](beast::error_code error, Tcp::socket socket)
			    {
				    if (!error && (m_owner.m_nClientMax < 0 ||
				                   m_sessions.size() < static_cast<size_t>(m_owner.m_nClientMax)))
				    {
					    startSession(*this, socket);
				    }
				    if (!m_listener.is_open())
				    {
					    return;
				    }
				    if (error)
				    {
					    m_acceptRetry.expires_after(std::chrono::seconds(1));
					    m_acceptRetry.async_wait(
					        [this](beast::error_code retryError)
					        {
						        if (!retryError && m_listener.is_open())
						        {
							        accept();
						        }
					        });
				    }
				    else
				    {
					    accept();
				    }
			    });
		}

		void close(void)
		{
			beast::error_code ignored;
			m_acceptRetry.cancel();
			m_listener.close(ignored);
			while (!m_sessions.empty())
			{
				auto session = m_sessions.begin()->second;
				session->close();
			}
			m_io.stop();
		}

		w_WebSocketServer &m_owner;
		net::io_context m_io{1};
		Tcp::acceptor m_listener{m_io};
		net::steady_timer m_acceptRetry{m_io};
		std::unordered_map<uint64_t, std::shared_ptr<Session>> m_sessions;
		uint64_t m_nextClient = 0;
	};

	w_WebSocketServer::w_WebSocketServer()
	{
	}

	w_WebSocketServer::~w_WebSocketServer()
	{
		stop();
	}

	bool w_WebSocketServer::loadConfig(void)
	{
		IF_F(!this->w_IOBase::loadConfig());
		json &config = *m_pJ;

		jKv(config, "wsMode", m_wsMode);
		jKv(config, "host", m_host);
		jKv(config, "port", m_port);
		jKv(config, "tOutMs", m_tOutMs);
		jKv(config, "nClientMax", m_nClientMax);
		jKv(config, "bReadAllClients", m_bReadAllClients);

		return true;
	}

	bool w_WebSocketServer::saveConfig(bool bExport)
	{
		IF_F(!w_IOBase::saveConfig(false));

		json &config = *m_pJ;
		config["wsMode"] = m_wsMode;
		config["host"] = m_host;
		config["port"] = m_port;
		config["tOutMs"] = m_tOutMs;
		config["nClientMax"] = m_nClientMax;
		config["bReadAllClients"] = m_bReadAllClients;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_WebSocketServer::link(InstanceMgr *pM)
	{
		IF_F(!this->w_IOBase::link(pM));
		m_pM = pM;
		return true;
	}

	bool w_WebSocketServer::start(void)
	{
		if (!m_pT || !m_pTr || !bStopped())
		{
			return false;
		}
		{
			std::lock_guard<std::mutex> lock(m_readMutex);
			m_bStopping = false;
			m_bReadPaused = false;
		}
		m_ioStatus = io_closed;
		if (!w_IOBase::start())
		{
			stop();
			return false;
		}
		return true;
	}

	void w_WebSocketServer::pause(void)
	{
		{
			std::lock_guard<std::mutex> lock(m_readMutex);
			m_bReadPaused = true;
		}
		w_IOBase::pause();
	}

	void w_WebSocketServer::resume(void)
	{
		{
			std::lock_guard<std::mutex> lock(m_readMutex);
			m_bReadPaused = false;
		}
		w_IOBase::resume();
		std::lock_guard<std::mutex> lock(m_backendMutex);
		if (m_backend)
		{
			net::post(m_backend->m_io,
			          [backend = m_backend.get()]
			          {
				          for (const auto &entry : backend->m_sessions)
				          {
					          if (entry.second->m_waitingRead)
					          {
						          entry.second->deliver();
					          }
				          }
			          });
		}
	}

	void w_WebSocketServer::stop(void)
	{
		{
			std::lock_guard<std::mutex> lock(m_readMutex);
			m_bStopping = true;
		}
		w_IOBase::stop();
		m_ioStatus = io_closed;
	}

	void w_WebSocketServer::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_IOBase::console(pConsole);
		(static_cast<w_Console *>(pConsole))->addMsg("nClients: " + i2str(nClient()), 1);
	}

	int w_WebSocketServer::nClient(void)
	{
		std::lock_guard<std::mutex> lock(m_clientMutex);
		return m_vClient.size();
	}

	w_WebSocket *w_WebSocketServer::getClient(int idx)
	{
		std::lock_guard<std::mutex> lock(m_clientMutex);
		if (idx < 0 || static_cast<size_t>(idx) >= m_vClient.size())
		{
			return nullptr;
		}
		return m_vClient[idx]->m_pWS;
	}

	bool w_WebSocketServer::sendPacket(uint64_t client, const BYTE_PACKET &bp)
	{
		if (m_wsMode == wsSocket_bin || m_wsMode == wsSocket_txt)
		{
			return sendClient(client, bp, m_wsMode == wsSocket_bin);
		}
		if (m_wsMode != wsSocket_bin_bcast && m_wsMode != wsSocket_txt_bcast)
		{
			return false;
		}

		vector<std::shared_ptr<WSClient>> vClient;
		{
			std::lock_guard<std::mutex> lock(m_clientMutex);
			vClient = m_vClient;
		}
		bool bSent = false;
		for (const auto &pClient : vClient)
		{
			if (!m_pT->bRun())
			{
				return false;
			}
			if (pClient->m_pWS->bOpen() &&
			    sendClient(pClient->m_wsConn, bp, m_wsMode == wsSocket_bin_bcast))
			{
				bSent = true;
			}
		}
		return bSent;
	}

	bool w_WebSocketServer::sendClient(uint64_t client, const BYTE_PACKET &bp, bool binary)
	{
		std::shared_ptr<Backend> backend;
		{
			std::lock_guard<std::mutex> lock(m_backendMutex);
			backend = m_backend;
		}
		if (!backend)
		{
			return false;
		}
		auto result = std::make_shared<std::promise<bool>>();
		auto completed = result->get_future();
		net::post(backend->m_io,
		          [pBackend = backend.get(), client, bytes = bp.m_vB, binary, result]() mutable
		          {
			          sendToClient(pBackend, client, bytes, binary, result);
		          });
		while (m_pT->bRun())
		{
			if (completed.wait_for(std::chrono::milliseconds(20)) == std::future_status::ready)
			{
				return completed.get();
			}
		}
		return false;
	}

	void w_WebSocketServer::cbOpen(uint64_t client, const string &addr, const string &port)
	{
		std::lock_guard<std::mutex> lock(m_clientMutex);
		if (m_nClientMax >= 0 && m_vClient.size() >= static_cast<size_t>(m_nClientMax))
		{
			return;
		}

		json socketConfig = json::object();
		socketConfig["name"] = this->getName() + ".WS" + i2str(m_vClient.size());
		socketConfig["class"] = "w_WebSocket";
		socketConfig["thread"] = {{"fps", 1}};

		auto pClient = std::make_shared<WSClient>();
		pClient->m_pJcfg = std::make_shared<JsonCfg>();
		pClient->m_pJcfg->setJson(socketConfig);
		pClient->m_pWS = new w_WebSocket();
		w_WebSocket *pWS = pClient->m_pWS;
		pWS->setName(socketConfig["name"].get<string>());
		pWS->setConfig(pClient->m_pJcfg.get(), pClient->m_pJcfg->getJson());
		if (!pWS->loadConfig() || !pWS->link(m_pM))
		{
			LOG_E("Accepted WebSocket configuration failed");
			return;
		}
		pWS->setIOStatus(io_opened);
		pClient->m_wsConn = client;
		m_vClient.push_back(pClient);

		LOG_I("Connection opened, addr: " + addr + ", port: " + port);
	}

	void w_WebSocketServer::cbClose(uint64_t client)
	{
		std::lock_guard<std::mutex> lock(m_clientMutex);
		for (auto it = m_vClient.begin(); it != m_vClient.end(); ++it)
		{
			if ((*it)->m_wsConn == client)
			{
				(*it)->m_pWS->setIOStatus(io_closed);
				m_vClient.erase(it);
				LOG_I("Connection closed");
				return;
			}
		}
	}

	bool w_WebSocketServer::cbMessage(uint64_t client,
	                                  const unsigned char *msg, uint64_t size, int type)
	{
		// Coordinate delivery with pause/stop. The IO worker preserves message
		// ordering and creates timestamps when messages enter the packet streams.
		std::unique_lock<std::mutex> readLock(m_readMutex);
		if (m_bStopping)
		{
			return true;
		}
		if (m_bReadPaused)
		{
			return false;
		}

		std::shared_ptr<WSClient> pClient;
		bool bDefaultClient = false;
		{
			std::lock_guard<std::mutex> lock(m_clientMutex);
			pClient = findWSClient(client);
			if (!pClient)
			{
				return true;
			}
			bDefaultClient = pClient == m_vClient.front();
		}

		vector<uint8_t> vB(msg, msg + size);
		d_BytePacketStream *pStreamout = pClient->m_pWS->getBytePacketStreamOut();
		if (pStreamout)
		{
			pStreamout->add({{vB, getTns()}});
		}
		// Default routing remains first-client-only; command servers can opt in
		// to receiving complete messages from every accepted connection.
		if (m_pBpStreamout && (bDefaultClient || m_bReadAllClients))
		{
			m_pBpStreamout->add({{vB, getTns()}});
		}
		readLock.unlock();

		LOG_I("Received message: " + string(reinterpret_cast<const char *>(msg), size) +
		      ", size: " + i2str(size) + ", type: " + i2str(type));
		return true;
	}

	std::shared_ptr<WSClient> w_WebSocketServer::findWSClient(uint64_t wsCli)
	{
		for (const auto &pClient : m_vClient)
		{
			if (pClient->m_wsConn == wsCli)
			{
				return pClient;
			}
		}
		return nullptr;
	}

	void w_WebSocketServer::updateW(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();
			if (!m_pT->bRun())
			{
				break;
			}

			vector<std::shared_ptr<WSClient>> vClient;
			{
				std::lock_guard<std::mutex> lock(m_clientMutex);
				vClient = m_vClient;
			}
			if (m_pBpStreamin && !vClient.empty())
			{
				vector<BYTE_PACKET> vBp;
				m_pBpStreamin->get(vBp, m_tLastBpStreamIn);
				for (const BYTE_PACKET &bp : vBp)
				{
					if (!m_pT->bRun() || !sendPacket(vClient.front()->m_wsConn, bp))
					{
						break;
					}
					m_tLastBpStreamIn = bp.m_tStamp;
				}
			}

			for (const auto &pClient : vClient)
			{
				w_WebSocket *pWS = pClient->m_pWS;
				if (!pWS->bOpen())
				{
					continue;
				}
				d_BytePacketStream *pStreamin = pWS->getBytePacketStreamIn();
				if (!pStreamin)
				{
					continue;
				}

				vector<BYTE_PACKET> vBp;
				pStreamin->get(vBp, pClient->m_tLastBpStreamIn);
				for (const BYTE_PACKET &bp : vBp)
				{
					if (!m_pT->bRun() || !sendPacket(pClient->m_wsConn, bp))
					{
						break;
					}
					pClient->m_tLastBpStreamIn = bp.m_tStamp;
				}
			}
		}
	}

	void w_WebSocketServer::updateR(void)
	{
		while (m_pTr->bRun())
		{
			auto backend = std::make_shared<Backend>(*this);
			string error;
			if (!backend->open(error))
			{
				LOG_E("WebSocket listener: " + error);
				m_pTr->sleepT(kNsPerSec);
				continue;
			}
			{
				std::lock_guard<std::mutex> lock(m_backendMutex);
				m_backend = backend;
			}
			m_ioStatus = io_opened;
			while (m_pTr->bRun() && !backend->m_io.stopped())
			{
				backend->m_io.run_for(std::chrono::milliseconds(20));
			}
			backend->close();
			{
				std::lock_guard<std::mutex> lock(m_backendMutex);
				m_backend.reset();
			}
			m_ioStatus = io_closed;
		}
	}

}
