#ifndef XBOARD_HTTP_CLIENT_H
#define XBOARD_HTTP_CLIENT_H

#include <string>

#include "third_party/handy/handy/http.h"
#include "third_party/handy/handy/event_base.h"
#include "third_party/handy/handy/conn.h"
#include "third_party/handy/handy/util.h"

namespace xbrother{

	class httpClient{
		public:
			handy::HttpResponse &POST(const std::string &url,handy::HttpRequest &req);
			handy::HttpResponse &GET(const std::string &url,handy::HttpRequest &req);
			handy::HttpResponse &DELETE(const std::string &url,handy::HttpRequest &req);
			handy::HttpResponse &DoRequest(const std::string &method, const std::string &url,handy::HttpRequest &req);
			handy::HttpRequest &GetRequest(){ return client_.getRequest(); }

			//超时时间单位毫秒
			httpClient(std::string host, unsigned short port,int timeout=30000);

			bool isClientOK();

			void isValidClient();

			~httpClient();

		private:
			std::string host_;
			unsigned  short port_;
			bool complate_;
			int timeout_;
			handy::EventBase events;
			handy::HttpConnPtr client_;
	};

}
#endif //XBOARD_HTTP_CLIENT_H
