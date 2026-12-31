#ifndef OPENKAI_NET_HTTP_CLIENT_H
#define OPENKAI_NET_HTTP_CLIENT_H

#include "../Base/Base.h"

#include <event2/event.h>
#include <event2/buffer.h>
#include <event2/http.h>
#include <event2/http_struct.h>
#include <event2/keyvalq_struct.h>
#include <cstddef>

// (default)
constexpr char kHTTPContentTypeURLEncoded[] = "application/json";
// (use for files: picture, mp3, tar-file etc.)
constexpr char kHTTPContentTypeFormData[] = "multipart/form-data";
// (use for plain text)
constexpr char kHTTPContentTypeTextPlain[] = "text/plain";

constexpr int kRequestPostFlag = 2;
constexpr int kRequestGetFlag = 3;

namespace kai
{

	struct HttpRequestGet
	{
		struct evhttp_uri *m_uri;
		struct event_base *m_base;
		struct evhttp_connection *m_cn;
		struct evhttp_request *m_req;
		char **m_image;
		size_t m_imageSize;
		char *m_contentType;
		char *m_postData;
	};

	// struct http_request_post {
	// struct evhttp_uri *uri;
	// struct event_base *base;
	// struct evhttp_connection *cn;
	// struct evhttp_request *req;
	// char *m_contentType;
	// char *m_postData;
	// };

	class HttpClient
	{
	public:
		HttpClient();
		~HttpClient();

		int init();
		int uninit();
		int getImage(const char *url, char **image, size_t &imagesize);
		int postImageInfo(const char *url, const char *databuffer);

	private:
		struct event_base *m_base;
	};

}
#endif
