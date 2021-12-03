#ifndef XBOARD_HTTP_CLIENT_H
#define XBOARD_HTTP_CLIENT_H

#include <string>
#include "third_party/handy/handy/handy/http.h"
#include "third_party/handy/handy/handy/event_base.h"
#include "third_party/handy/handy/handy/conn.h"
#include "third_party/handy/handy/handy/util.h"

namespace  xbrother{

	class  httpClient{
		public:
			handy::HttpResponse &POST(const std::string &url,handy::HttpRequest &req);
			handy::HttpResponse &GET(const std::string &url,handy::HttpRequest &req);
			handy::HttpResponse &DELETE(const std::string &url,handy::HttpRequest &req);
			handy::HttpResponse &DoRequest(const std::string &method, const std::string &url,handy::HttpRequest &req);
			handy::HttpRequest &GetRequest(){
				return client_.getRequest();
			}

			//超时时间单位毫秒
			httpClient(std::string host, unsigned short port,int timeout=30000):
				host_(host),
				port_(port),
				timeout_(timeout),
				complate_(false),
				client_(handy::HttpConnPtr(handy::TcpConn::createConnection(&events,host,port))){
					client_->setReconnectInterval(-1);
					client_.onHttpMsg([this](const handy::TcpConnPtr &conn){
							complate_ = true;
							});
				}

			bool isClientOK(){
				switch (client_->getState()) {
					case handy::TcpConn::Invalid:
					case handy::TcpConn::Closed:
					case handy::TcpConn::Failed: {
													 return false;
												 }
				}
				return true;
			}

			void isValidClient(){
				complate_=false;
				switch (client_->getState()){
					case handy::TcpConn::Invalid:
					case handy::TcpConn::Closed:
					case handy::TcpConn::Failed:{
													client_->closeNow();
													client_=handy::TcpConn::createConnection(&events,host_,port_);
													client_->setReconnectInterval(-1);
													client_.onHttpMsg([this](const handy::TcpConnPtr &conn){
															complate_=true;
															});
												}
				}
			}

			~httpClient(){
				events.exit();
				client_->close();
			}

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
