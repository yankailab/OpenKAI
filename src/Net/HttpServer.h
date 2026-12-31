#ifndef OPENKAI_NET_HTTP_SERVER_H
#define OPENKAI_NET_HTTP_SERVER_H

// Framework consumers include ncurses, whose timeout() macro collides with Asio.
#pragma push_macro("timeout")
#undef timeout
#include <boost/asio/io_context.hpp>
#include <boost/beast/core/tcp_stream.hpp>
#include <boost/beast/http/message.hpp>
#include <boost/beast/http/string_body.hpp>
#pragma pop_macro("timeout")
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <cstddef>
#include <cstdint>

namespace kai
{
	// Small asynchronous static-file server. No framework or geometry dependency.
	// Configure/start/stop from the owning thread; stop joins the IO worker.
	class HttpServer
	{
	public:
		using Request = boost::beast::http::request<boost::beast::http::string_body>;
		using Upgrade = std::function<void(boost::beast::tcp_stream, Request)>;
		// Explicit URL-prefix -> filesystem-root mounts, each confined to its root.
		using Mounts = std::vector<std::pair<std::string, std::string>>;
		HttpServer();
		~HttpServer();
		HttpServer(const HttpServer &) = delete;
		HttpServer &operator=(const HttpServer &) = delete;

		boost::asio::io_context &context();
		// Failed initialization closes the listener and may be retried on this instance.
		bool start(const std::string &host, uint16_t port, const std::string &root,
		           Upgrade upgrade, std::string *error = nullptr, size_t maxConnections = 32,
		           const Mounts &mounts = {});
		void stop();
		uint16_t port() const;

	private:
		struct Impl;
		std::unique_ptr<Impl> m_impl;
	};
}
#endif
