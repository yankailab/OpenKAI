#include "HttpServer.h"

#include <boost/asio/ip/tcp.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <boost/beast/websocket/rfc6455.hpp>
#include <filesystem>
#include <algorithm>
#include <thread>

namespace kai
{
	namespace net = boost::asio;
	namespace beast = boost::beast;
	namespace http = beast::http;
	namespace fs = std::filesystem;
	using Tcp = net::ip::tcp;

	namespace
	{
		struct LongerMountPrefix
		{
			template <class Left, class Right>
			bool operator()(const Left &left, const Right &right) const
			{
				return left.first.size() > right.first.size();
			}
		};
	}

	static std::string mimeType(const fs::path &filePath)
	{
		const auto ext = filePath.extension().string();
		if (ext == ".html")
		{
			return "text/html; charset=utf-8";
		}
		if (ext == ".js" || ext == ".mjs")
		{
			return "text/javascript; charset=utf-8";
		}
		if (ext == ".css")
		{
			return "text/css; charset=utf-8";
		}
		if (ext == ".json")
		{
			return "application/json";
		}
		if (ext == ".svg")
		{
			return "image/svg+xml";
		}
		if (ext == ".png")
		{
			return "image/png";
		}
		if (ext == ".jpg" || ext == ".jpeg")
		{
			return "image/jpeg";
		}
		if (ext == ".webp")
		{
			return "image/webp";
		}
		if (ext == ".glb")
		{
			return "model/gltf-binary";
		}
		if (ext == ".gltf")
		{
			return "model/gltf+json";
		}
		if (ext == ".wasm")
		{
			return "application/wasm";
		}
		if (ext == ".ico")
		{
			return "image/x-icon";
		}
		return "application/octet-stream";
	}

	struct HttpServer::Impl
	{
		struct Session : std::enable_shared_from_this<Session>
		{
			Session(Impl &server, Tcp::socket socket)
			    : m_server(server), m_stream(std::move(socket))
			{
				++m_server.m_active;
				m_parser.header_limit(8192);
				m_parser.body_limit(0);
			}

			~Session()
			{
				--m_server.m_active;
			}

			void run()
			{
				m_stream.expires_after(std::chrono::seconds(10));
				http::async_read(m_stream, m_buffer, m_parser,
				                 [self = shared_from_this()](beast::error_code ec, size_t)
				                 {
					                 if (!ec)
					                 {
						                 self->respond();
					                 }
				                 });
			}

			template <class Body>
			void send(http::response<Body> response)
			{
				response.set(http::field::server, "OpenKAI");
				response.set("X-Content-Type-Options", "nosniff");
				response.set(http::field::cache_control, "no-cache");
				response.keep_alive(false);
				auto message = std::make_shared<http::response<Body>>(std::move(response));
				m_stream.expires_after(std::chrono::seconds(15));
				http::async_write(m_stream, *message,
				                  [self = shared_from_this(), message](beast::error_code, size_t)
				                  {
					                  beast::error_code ignored;
					                  self->m_stream.socket().shutdown(
					                      Tcp::socket::shutdown_send, ignored);
				                  });
			}

			void fail(http::status status)
			{
				http::response<http::string_body> errorResponse{status, 11};
				errorResponse.set(http::field::content_type, "text/plain; charset=utf-8");
				errorResponse.body() = std::string(http::obsolete_reason(status));
				errorResponse.prepare_payload();
				send(std::move(errorResponse));
			}

			void respond()
			{
				auto req = m_parser.release();
				if (beast::websocket::is_upgrade(req) && m_server.m_upgrade)
				{
					m_stream.expires_never();
					m_server.m_upgrade(std::move(m_stream), std::move(req));
					return;
				}
				if (req.method() != http::verb::get && req.method() != http::verb::head)
				{
					return fail(http::status::method_not_allowed);
				}
				std::string target(req.target());
				target = target.substr(0, target.find('?'));
				// Decode before checking containment, including encoded traversal/separators.
				std::string decoded;
				for (size_t charIdx = 0; charIdx < target.size(); ++charIdx)
				{
					unsigned char ch = target[charIdx];
					if (ch == '%')
					{
						// The shared library exports this call operator from the inline session.
						auto hex = [](char digit) -> int
						{
							if (digit >= '0' && digit <= '9')
							{
								return digit - '0';
							}
							if (digit >= 'a' && digit <= 'f')
							{
								return digit - 'a' + 10;
							}
							if (digit >= 'A' && digit <= 'F')
							{
								return digit - 'A' + 10;
							}
							return -1;
						};
						if (charIdx + 2 >= target.size() || hex(target[charIdx + 1]) < 0 ||
						    hex(target[charIdx + 2]) < 0)
						{
							return fail(http::status::bad_request);
						}
						ch = hex(target[charIdx + 1]) * 16 + hex(target[charIdx + 2]);
						charIdx += 2;
					}
					if (ch < 32 || ch == 127 || ch == '\\' || ch == ':')
					{
						return fail(http::status::bad_request);
					}
					decoded += static_cast<char>(ch);
				}
				if (decoded.empty() || decoded.front() != '/')
				{
					return fail(http::status::bad_request);
				}
				if (decoded == "/")
				{
					decoded = "/index.html";
				}
				const fs::path *root = &m_server.m_root;
				std::string relative = decoded.substr(1);
				for (const auto &mount : m_server.m_mounts)
				{
					if (decoded == mount.first ||
					    decoded.compare(0, mount.first.size() + 1, mount.first + "/") == 0)
					{
						root = &mount.second;
						relative = decoded.size() == mount.first.size()
						               ? ""
						               : decoded.substr(mount.first.size() + 1);
						break;
					}
				}
				std::error_code ec;
				const auto path = fs::canonical(*root / relative, ec);
				if (ec)
				{
					return fail(http::status::not_found);
				}
				auto component = path.begin();
				for (auto r = root->begin(); r != root->end(); ++r, ++component)
				{
					if (component == path.end() || *component != *r)
					{
						return fail(http::status::forbidden);
					}
				}
				if (!fs::is_regular_file(path, ec) || ec)
				{
					return fail(http::status::not_found);
				}
				beast::error_code fileError;
				http::file_body::value_type body;
				body.open(path.string().c_str(), beast::file_mode::scan, fileError);
				if (fileError)
				{
					return fail(http::status::not_found);
				}
				if (req.method() == http::verb::head)
				{
					http::response<http::empty_body> headResponse{http::status::ok, 11};
					headResponse.set(http::field::content_type, mimeType(path));
					headResponse.content_length(body.size());
					return send(std::move(headResponse));
				}
				http::response<http::file_body> fileResponse{http::status::ok, 11};
				fileResponse.set(http::field::content_type, mimeType(path));
				fileResponse.content_length(body.size());
				fileResponse.body() = std::move(body);
				send(std::move(fileResponse));
			}

			Impl &m_server;
			beast::tcp_stream m_stream;
			beast::flat_buffer m_buffer{16384};
			http::request_parser<http::string_body> m_parser;
		};

		void accept()
		{
			// Keep this callback body here so optimized builds retain its exported operator.
			m_acceptor.async_accept(
			    [this](beast::error_code ec, Tcp::socket socket)
			    {
				    if (!ec && m_active < m_limit)
				    {
					    beast::error_code ignored;
					    socket.set_option(Tcp::no_delay(true), ignored);
					    std::make_shared<Session>(*this, std::move(socket))->run();
				    }
				    if (ec != net::error::operation_aborted && m_acceptor.is_open())
				    {
					    accept();
				    }
			    });
		}

		net::io_context m_io{1};
		Tcp::acceptor m_acceptor{m_io};
		std::thread m_worker;
		fs::path m_root;
		std::vector<std::pair<std::string, fs::path>> m_mounts;
		Upgrade m_upgrade;
		size_t m_active = 0;
		size_t m_limit = 32;
		uint16_t m_boundPort = 0;
		bool m_started = false;
	};

	HttpServer::HttpServer() : m_impl(new Impl)
	{
	}

	HttpServer::~HttpServer()
	{
		stop();
	}

	net::io_context &HttpServer::context()
	{
		return m_impl->m_io;
	}

	bool HttpServer::start(const std::string &host, uint16_t port, const std::string &root,
	    Upgrade upgrade, std::string *error, size_t maxConnections, const Mounts &mounts)
	{
		try
		{
			if (m_impl->m_started)
			{
				throw std::runtime_error(
				    "HttpServer already started; create a new instance to restart");
			}
			m_impl->m_root = fs::canonical(root);
			if (!fs::is_directory(m_impl->m_root))
			{
				throw std::runtime_error("Invalid HTTP root");
			}
			m_impl->m_mounts.clear();
			for (const auto &mount : mounts)
			{
				const auto &prefix = mount.first;
				if (prefix.size() < 2 || prefix.front() != '/' || prefix.back() == '/' ||
				    prefix.find_first_of("%?#\\:") != std::string::npos ||
				    prefix.find("//") != std::string::npos)
				{
					throw std::runtime_error("Invalid HTTP mount prefix: " + prefix);
				}
				for (const auto &component : fs::path(prefix))
				{
					if (component == "." || component == "..")
					{
						throw std::runtime_error("Invalid HTTP mount prefix: " + prefix);
					}
				}
				for (const auto &existing : m_impl->m_mounts)
				{
					if (existing.first == prefix)
					{
						throw std::runtime_error("Duplicate HTTP mount prefix: " + prefix);
					}
				}
				auto directory = fs::canonical(mount.second);
				if (!fs::is_directory(directory))
				{
					throw std::runtime_error("Invalid HTTP mount root: " + mount.second);
				}
				m_impl->m_mounts.emplace_back(prefix, std::move(directory));
			}
			std::sort(m_impl->m_mounts.begin(), m_impl->m_mounts.end(), LongerMountPrefix{});
			Tcp::resolver resolver(m_impl->m_io);
			auto endpoint = resolver.resolve(host, std::to_string(port), Tcp::resolver::passive)
			                    .begin()
			                    ->endpoint();
			m_impl->m_acceptor.open(endpoint.protocol());
			m_impl->m_acceptor.set_option(Tcp::acceptor::reuse_address(true));
			m_impl->m_acceptor.bind(endpoint);
			m_impl->m_acceptor.listen();
			m_impl->m_boundPort = m_impl->m_acceptor.local_endpoint().port();
			m_impl->m_limit = maxConnections;
			m_impl->m_upgrade = std::move(upgrade);
			m_impl->accept();
			m_impl->m_worker = std::thread(
			    [this]
			    {
				    m_impl->m_io.run();
			    });
			m_impl->m_started = true;
			return true;
		}
		catch (const std::exception &cause)
		{
			if (error)
			{
				*error = cause.what();
			}
			beast::error_code ignored;
			m_impl->m_acceptor.close(ignored);
			m_impl->m_boundPort = 0;
			return false;
		}
	}

	void HttpServer::stop()
	{
		m_impl->m_io.stop();
		if (m_impl->m_worker.joinable())
		{
			m_impl->m_worker.join();
		}
		beast::error_code ignored;
		m_impl->m_acceptor.close(ignored);
	}

	uint16_t HttpServer::port() const
	{
		return m_impl->m_boundPort;
	}
}
