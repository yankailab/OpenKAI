#include "HttpClient.h"

namespace kai
{

	/************************** Ahead Declare ******************************/
	void httpRequestPostCb(struct evhttp_request *req, void *arg);
	void httpRequestGetCb(struct evhttp_request *req, void *arg);
	int startUrlRequest(struct HttpRequestGet *httpReq, int reqGetFlag);
	void *startHttpRequest(struct event_base *base, const char *url, int reqGetFlag,
							 const char *contentType, const char *data, char **image);
	void httpRequestFree(struct HttpRequestGet *httpReqGet, int reqGetFlag);


	HttpClient::HttpClient()
	{
	}

	HttpClient::~HttpClient()
	{
	}

	int HttpClient::init()
	{
		m_base = event_base_new();
		return 0;
	}

	int HttpClient::uninit()
	{
		event_base_free(m_base);
		return 0;
	}

	int HttpClient::getImage(const char *url, char **image, size_t &imagesize)
	{
		imagesize = 0;
		struct HttpRequestGet *httpReqGet = static_cast<HttpRequestGet *>(startHttpRequest(
			m_base,
			url,
			kRequestGetFlag,
			nullptr, nullptr, image));

		event_base_dispatch(m_base);
		if (httpReqGet->m_image != nullptr)
		{
			imagesize = httpReqGet->m_imageSize;
		}

		httpRequestFree(httpReqGet, kRequestGetFlag);

		return 0;
	}

	int HttpClient::postImageInfo(const char *url, const char *databuffer)
	{
		printf("postImageInfo url: %s\r\n", url);
		struct HttpRequestGet *httpReqPost = static_cast<HttpRequestGet *>(startHttpRequest(m_base,
																						url,
																						kRequestPostFlag,
																						kHTTPContentTypeURLEncoded,
																						databuffer, nullptr));
		event_base_dispatch(m_base);
		httpRequestFree(static_cast<struct HttpRequestGet *>(httpReqPost), kRequestPostFlag);

		return 0;
	}



	/************************** Tools Function ******************************/
	static inline void printRequestHeadInfo(struct evkeyvalq *header)
	{
		struct evkeyval *firstNode = header->tqh_first;
		while (firstNode)
		{
			// MITLog_DetPrintf(MITLOG_LEVEL_COMMON, "key:%s  value:%s", first_node->key, first_node->value);
			firstNode = firstNode->next.tqe_next;
		}
	}

	static inline void printUriPartsInfo(const struct evhttp_uri *httpUri)
	{
		/*MITLog_DetPrintf(MITLOG_LEVEL_COMMON, "scheme:%s", evhttp_uri_get_scheme(http_uri));
		MITLog_DetPrintf(MITLOG_LEVEL_COMMON, "host:%s", evhttp_uri_get_host(http_uri));
		MITLog_DetPrintf(MITLOG_LEVEL_COMMON, "path:%s", evhttp_uri_get_path(http_uri));
		MITLog_DetPrintf(MITLOG_LEVEL_COMMON, "port:%d", evhttp_uri_get_port(http_uri));
		MITLog_DetPrintf(MITLOG_LEVEL_COMMON, "query:%s", evhttp_uri_get_query(http_uri));
		MITLog_DetPrintf(MITLOG_LEVEL_COMMON, "userinfo:%s", evhttp_uri_get_userinfo(http_uri));
		MITLog_DetPrintf(MITLOG_LEVEL_COMMON, "fragment:%s", evhttp_uri_get_fragment(http_uri));*/
	}

	/************************** Request Function ******************************/
	void httpRequestPostCb(struct evhttp_request *req, void *arg)
	{
		if (req == nullptr)
			return;

		struct HttpRequestGet *httpReqPost = static_cast<struct HttpRequestGet *>(arg);
		switch (req->response_code)
		{
		case HTTP_OK:
		{
			struct evbuffer *buf = evhttp_request_get_input_buffer(req);
			size_t len = evbuffer_get_length(buf);
			// MITLog_DetPuts(MITLOG_LEVEL_COMMON, "print the head info:");
			printRequestHeadInfo(req->output_headers);

			// MITLog_DetPrintf(MITLOG_LEVEL_COMMON, "len:%zu  body size:%zu", len, req->body_size);
			char *tmp = static_cast<char *>(malloc(len + 1));
			memcpy(tmp, evbuffer_pullup(buf, -1), len);
			tmp[len] = '\0';
			// MITLog_DetPuts(MITLOG_LEVEL_COMMON, "print the body:");
			// MITLog_DetPrintf(MITLOG_LEVEL_COMMON, "HTML BODY:%s", tmp);
			free(tmp);

			event_base_loopexit(httpReqPost->m_base, 0);
			break;
		}
		case HTTP_MOVEPERM:
			// MITLog_DetPrintf(MITLOG_LEVEL_ERROR, "%s", "the uri moved permanently");
			break;
		case HTTP_MOVETEMP:
		{
			const char *newLocation = evhttp_find_header(req->input_headers, "Location");
			struct evhttp_uri *newUri = evhttp_uri_parse(newLocation);
			evhttp_uri_free(httpReqPost->m_uri);
			httpReqPost->m_uri = newUri;
			startUrlRequest(static_cast<struct HttpRequestGet *>(httpReqPost), kRequestPostFlag);
			return;
		}

		default:
			event_base_loopexit(httpReqPost->m_base, 0);
			return;
		}
	}

	void httpRequestGetCb(struct evhttp_request *req, void *arg)
	{
		if (req == nullptr)
			return;

		struct HttpRequestGet *httpReqGet = static_cast<struct HttpRequestGet *>(arg);
		switch (req->response_code)
		{
		case HTTP_OK:
		{
			struct evbuffer *buf = evhttp_request_get_input_buffer(req);
			size_t len = evbuffer_get_length(buf);
			// MITLog_DetPuts(MITLOG_LEVEL_COMMON, "print the head info:");
			printRequestHeadInfo(req->output_headers);

			httpReqGet->m_imageSize = 0;
			if (len > 0)
			{
				// MITLog_DetPrintf(MITLOG_LEVEL_COMMON, "len:%zu  body size:%zu", len, req->body_size);
				(*httpReqGet->m_image) = static_cast<char *>(malloc(len));
				memcpy(*(httpReqGet->m_image), evbuffer_pullup(buf, -1), len);
				httpReqGet->m_imageSize = len;
				// MITLog_DetPuts(MITLOG_LEVEL_COMMON, "print the body:");
				// MITLog_DetPrintf(MITLOG_LEVEL_COMMON, "HTML BODY:%s", tmp);
			}

			event_base_loopexit(httpReqGet->m_base, 0);
			break;
		}
		case HTTP_MOVEPERM:
			// MITLog_DetPrintf(MITLOG_LEVEL_ERROR, "%s", "the uri moved permanently");
			break;
		case HTTP_MOVETEMP:
		{
			const char *newLocation = evhttp_find_header(req->input_headers, "Location");
			struct evhttp_uri *newUri = evhttp_uri_parse(newLocation);
			evhttp_uri_free(httpReqGet->m_uri);
			httpReqGet->m_uri = newUri;
			startUrlRequest(httpReqGet, kRequestGetFlag);
			return;
		}

		default:
			event_base_loopexit(httpReqGet->m_base, 0);
			return;
		}
	}

	int startUrlRequest(struct HttpRequestGet *httpReq, int reqGetFlag)
	{
		if (httpReq->m_cn)
			evhttp_connection_free(httpReq->m_cn);
		if (httpReq->m_uri == nullptr)
			return -1;

		int port = evhttp_uri_get_port(httpReq->m_uri);
		if (port == -1)
			return -1;
		httpReq->m_cn = evhttp_connection_base_new(httpReq->m_base,
												  nullptr,
												  evhttp_uri_get_host(httpReq->m_uri),
												  (port == -1 ? 80 : port));

		/**
		 * Request will be released by evhttp connection
		 * See info of evhttp_make_request()
		 */
		if (reqGetFlag == kRequestPostFlag)
		{
			httpReq->m_req = evhttp_request_new(httpRequestPostCb, httpReq);
		}
		else if (reqGetFlag == kRequestGetFlag)
		{
			httpReq->m_req = evhttp_request_new(httpRequestGetCb, httpReq);
		}

		if (reqGetFlag == kRequestPostFlag)
		{
			const char *path = evhttp_uri_get_path(httpReq->m_uri);
			evhttp_make_request(httpReq->m_cn, httpReq->m_req, EVHTTP_REQ_POST,
								path ? path : "/");
			/** Set the post data */
			struct HttpRequestGet *httpReqPost = static_cast<struct HttpRequestGet *>(httpReq);
			evbuffer_add(httpReqPost->m_req->output_buffer, httpReqPost->m_postData, strlen(httpReqPost->m_postData));
			evhttp_add_header(httpReqPost->m_req->output_headers, "Content-Type", httpReqPost->m_contentType);
		}
		else if (reqGetFlag == kRequestGetFlag)
		{
			const char *query = evhttp_uri_get_query(httpReq->m_uri);
			const char *path = evhttp_uri_get_path(httpReq->m_uri);
			size_t querylen = 0;
			if (query != nullptr)
				querylen = (query ? strlen(query) : 0);
			size_t pathlen = (path ? strlen(path) : 0) + 1;

			size_t len = querylen + pathlen;
			char *pathQuery = nullptr;
			if (len > 1)
			{

				pathQuery = static_cast<char *>(calloc(len, sizeof(char)));
				if (query != nullptr)
					sprintf(pathQuery, "%s?%s", path, query);
				else
					sprintf(pathQuery, "%s", path);
			}
			evhttp_make_request(httpReq->m_cn, httpReq->m_req, EVHTTP_REQ_GET,
								pathQuery ? pathQuery : "/");
		}
		/** Set the header properties */
		evhttp_add_header(httpReq->m_req->output_headers, "Host", evhttp_uri_get_host(httpReq->m_uri));

		return 0;
	}

	/************************** New/Free Function ******************************/
	void *httpRequestNew(struct event_base *base, const char *url, int reqGetFlag,
						   const char *contentType, const char *data)
	{
		int len = 0;
		if (reqGetFlag == kRequestGetFlag)
		{
			len = sizeof(struct HttpRequestGet);
		}
		else if (reqGetFlag == kRequestPostFlag)
		{
			len = sizeof(struct HttpRequestGet);
		}

		struct HttpRequestGet *httpReqGet = static_cast<HttpRequestGet *>(calloc(1, len));
		httpReqGet->m_uri = evhttp_uri_parse(url);
		printUriPartsInfo(httpReqGet->m_uri);

		httpReqGet->m_base = base;

		if (reqGetFlag == kRequestPostFlag)
		{
			struct HttpRequestGet *httpReqPost = static_cast<struct HttpRequestGet *>(httpReqGet);
			if (contentType == nullptr)
			{
				contentType = kHTTPContentTypeURLEncoded;
			}

			httpReqPost->m_contentType = strdup(contentType);

			if (data == nullptr)
			{
				httpReqPost->m_postData = nullptr;
			}
			else
			{
				httpReqPost->m_postData = strdup(data);
			}
		}

		return httpReqGet;
	}

	void httpRequestFree(struct HttpRequestGet *httpReqGet, int reqGetFlag)
	{
		if (httpReqGet->m_cn != nullptr)
			evhttp_connection_free(httpReqGet->m_cn);
		if (httpReqGet->m_uri != nullptr)
			evhttp_uri_free(httpReqGet->m_uri);

		if (reqGetFlag == kRequestGetFlag)
		{
			free(httpReqGet);
		}
		else if (reqGetFlag == kRequestPostFlag)
		{
			struct HttpRequestGet *httpReqPost = static_cast<struct HttpRequestGet *>(httpReqGet);
			if (httpReqPost->m_contentType)
			{
				free(httpReqPost->m_contentType);
			}
			if (httpReqPost->m_postData)
			{
				free(httpReqPost->m_postData);
			}
			free(httpReqPost);
		}

		httpReqGet = nullptr;
	}

	/************************** Start POST/GET Function ******************************/
	void *startHttpRequest(struct event_base *base, const char *url, int reqGetFlag,
							 const char *contentType, const char *data, char **image)
	{
		struct HttpRequestGet *httpReqGet = static_cast<HttpRequestGet *>(httpRequestNew(base, url, reqGetFlag, contentType, data));
		httpReqGet->m_image = image;
		startUrlRequest(httpReqGet, reqGetFlag);

		return httpReqGet;
	}

}