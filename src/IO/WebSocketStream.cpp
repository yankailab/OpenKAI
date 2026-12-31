#include "WebSocketStream.h"

#include <boost/asio/post.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/websocket.hpp>
#include <atomic>
#include <mutex>
#include <unordered_map>

namespace kai
{
	namespace net = boost::asio;
	namespace beast = boost::beast;
	namespace ws = beast::websocket;

	template <class Session>
	static void completeHello(const std::shared_ptr<Session> &self, const beast::error_code &ec)
	{
		if (ec)
		{
			return self->close();
		}
		self->m_writing = false;
		self->send();
	}

	static void
	routeUpgrade(const std::vector<std::pair<std::string, HttpServer::Upgrade>> &handlers,
	             beast::tcp_stream &stream, HttpServer::Request &request)
	{
		for (const auto &entry : handlers)
		{
			if (request.target() == entry.first)
			{
				return entry.second(std::move(stream), std::move(request));
			}
		}
		auto socket = std::make_shared<beast::tcp_stream>(std::move(stream));
		auto response = std::make_shared<beast::http::response<beast::http::string_body>>(
		    beast::http::status::not_found, request.version());
		response->body() = "Unknown WebSocket stream";
		response->prepare_payload();
		socket->expires_after(std::chrono::seconds(5));
		beast::http::async_write(*socket, *response,
		                         [socket, response](beast::error_code, size_t)
		                         {
		                         });
	}

	template <class State>
	static void notifySessions(const std::shared_ptr<State> &state)
	{
		{
			std::lock_guard<std::mutex> lock(state->m_mutex);
			state->m_notification = false;
		}
		for (auto it = state->m_sessions.begin(); it != state->m_sessions.end();)
		{
			if (auto session = it->second.lock())
			{
				++it;
				session->send();
			}
			else
			{
				it = state->m_sessions.erase(it);
			}
		}
	}

	struct WebSocketStream::State : std::enable_shared_from_this<State>
	{
		struct Session;
		State(net::io_context &io, std::string hello, size_t limit, Mode mode)
		    : m_io(io), m_hello(std::move(hello)), m_limit(limit), m_mode(mode)
		{
		}

		net::io_context &m_io;
		const std::string m_hello;
		const size_t m_limit;
		const Mode m_mode;
		std::atomic<size_t> m_clients{0};
		std::mutex m_mutex;
		Frame m_latest;
		uint64_t m_version = 0;
		bool m_notification = false;
		std::unordered_map<Session *, std::weak_ptr<Session>> m_sessions;

		struct Session : std::enable_shared_from_this<Session>
		{
			Session(std::shared_ptr<State> state, beast::tcp_stream stream)
			    : m_state(std::move(state)), m_socket(std::move(stream))
			{
				++m_state->m_clients;
				m_enabled = m_state->m_mode == Mode::TextPush;
			}

			~Session()
			{
				--m_state->m_clients;
			}

			void close()
			{
				if (m_closed)
				{
					return;
				}
				m_closed = true;
				m_state->m_sessions.erase(this);
				beast::error_code ignored;
				beast::get_lowest_layer(m_socket).socket().close(ignored);
			}

			void accept(HttpServer::Request request)
			{
				m_socket.set_option(ws::stream_base::timeout{
				    std::chrono::seconds(10), std::chrono::seconds(30), true});
				m_socket.read_message_max(4096);
				m_socket.write_buffer_bytes(65536);
				m_socket.async_accept(request,
				                      [self = shared_from_this()](beast::error_code ec)
				                      {
					                      if (ec)
					                      {
						                      return self->close();
					                      }
					                      self->m_socket.text(true);
					                      self->m_socket.async_write(
					                          net::buffer(self->m_state->m_hello),
					                          [self](beast::error_code ec, size_t)
					                          {
						                          completeHello(self, ec);
					                          });
					                      self->read();
				                      });
			}

			void read()
			{
				// Keep this callback body here so optimized builds retain its exported operator.
				m_socket.async_read(
				    m_input,
				    [self = shared_from_this()](beast::error_code ec, size_t)
				    {
					    if (ec)
					    {
						    return self->close();
					    }
					    // The push protocol has no client commands. Control ping/close frames
					    // are handled by Beast; application messages end the connection.
					    if (self->m_state->m_mode == Mode::TextPush)
					    {
						    return self->close();
					    }
					    const auto cmd = beast::buffers_to_string(self->m_input.data());
					    self->m_input.consume(self->m_input.size());
					    if (!self->m_socket.got_text())
					    {
						    return self->close();
					    }
					    if (cmd == "start")
					    {
						    self->m_enabled = true;
					    }
					    else if (cmd == "pause")
					    {
						    self->m_enabled = false;
					    }
					    else if (cmd == "next")
					    {
						    self->m_awaitingAck = false;
					    }
					    else
					    {
						    return self->close();
					    }
					    self->send();
					    self->read();
				    });
			}

			void send()
			{
				if (m_closed || m_writing || !m_enabled || m_awaitingAck)
				{
					return;
				}
				{
					std::lock_guard<std::mutex> lock(m_state->m_mutex);
					if (!m_state->m_latest || m_state->m_version == m_sentVersion)
					{
						return;
					}
					m_sending = m_state->m_latest;
					m_sentVersion = m_state->m_version;
				}
				m_writing = true;
				m_awaitingAck = m_state->m_mode == Mode::BinaryAcknowledged;
				m_socket.binary(m_state->m_mode == Mode::BinaryAcknowledged);
				m_socket.async_write(
				    net::buffer(*m_sending),
				    [self = shared_from_this()](beast::error_code ec, size_t)
				    {
					    self->m_sending.reset();
					    self->m_writing = false;
					    if (ec)
					    {
						    return self->close();
					    }
					    self->send(); // ACK may arrive before the write completion handler.
				    });
			}

			std::shared_ptr<State> m_state;
			ws::stream<beast::tcp_stream, false> m_socket;
			beast::flat_buffer m_input{4096};
			Frame m_sending;
			uint64_t m_sentVersion = 0;
			bool m_writing = true;
			bool m_enabled = false;
			bool m_awaitingAck = false;
			bool m_closed = false;
		};
	};

	WebSocketStream::WebSocketStream(net::io_context &io, std::string hello, size_t maxClients,
	                                 Mode mode)
	    : m_state(std::make_shared<State>(io, std::move(hello), maxClients, mode))
	{
	}

	WebSocketStream::~WebSocketStream() = default;

	HttpServer::Upgrade WebSocketStream::upgradeHandler()
	{
		return [state = m_state](beast::tcp_stream stream, HttpServer::Request request)
		{
			if (state->m_clients >= state->m_limit)
			{
				return;
			}
			auto session = std::make_shared<State::Session>(state, std::move(stream));
			state->m_sessions[session.get()] = session;
			session->accept(std::move(request));
		};
	}

	HttpServer::Upgrade
	WebSocketStream::routes(const std::vector<std::pair<std::string, WebSocketStream *>> &streams)
	{
		std::vector<std::pair<std::string, HttpServer::Upgrade>> handlers;
		for (const auto &entry : streams)
		{
			handlers.emplace_back(entry.first, entry.second->upgradeHandler());
		}
		return
		    [handlers = std::move(handlers)](beast::tcp_stream stream, HttpServer::Request request)
		{
			routeUpgrade(handlers, stream, request);
		};
	}

	void WebSocketStream::publish(Frame frame)
	{
		std::lock_guard<std::mutex> lock(m_state->m_mutex);
		m_state->m_latest = std::move(frame);
		++m_state->m_version;
		if (m_state->m_notification)
		{
			return;
		}
		m_state->m_notification = true;
		net::post(m_state->m_io,
		          [state = m_state]
		          {
			          notifySessions(state);
		          });
	}

	size_t WebSocketStream::nClient() const
	{
		return m_state->m_clients.load();
	}

	void WebSocketStream::stop()
	{
		while (!m_state->m_sessions.empty())
		{
			auto it = m_state->m_sessions.begin();
			if (auto session = it->second.lock())
			{
				session->close();
			}
			else
			{
				m_state->m_sessions.erase(it);
			}
		}
		std::lock_guard<std::mutex> lock(m_state->m_mutex);
		m_state->m_latest.reset();
	}
}
