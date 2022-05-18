#ifdef CAKE_INCLUDE_UTILS
#include "http_client.h"
#else
#include "pkg/util/net/http/http_client/http_client.h"
#endif

namespace  xbrother{

	handy::HttpResponse &httpClient::GET(const std::string &url, handy::HttpRequest &req) {
		isValidClient();
		//GET /test HTTP/1.1\n\nHost: 127.0.0.1:8000\r\nConnection: Keep-Alive\r\nContent-Length: 5\r\n\r\nhello
		req.method="GET";
		req.query_uri=url;
		req.headers["Host"] = host_+":"+std::to_string(port_);
		events.loop_once(20);
		client_.sendRequest(req);
		while(!complate_ && isClientOK()){
			events.loop_once(timeout_);
		}
		handy::HttpResponse &res = client_.getResponse();
		return res;
	}

	//发送post数据
	handy::HttpResponse &httpClient::POST(const std::string &url,handy::HttpRequest &req) {
		isValidClient();
		req.method="POST";
		req.headers["Host"] = host_+":"+std::to_string(port_);
		req.query_uri=url;
		handy::HttpResponse &res = client_.getResponse();
		events.loop_once(20);
		client_.sendRequest(req);
		while(!complate_ && isClientOK()){
			events.loop_once(timeout_);
		}
		return res;
	}

	//发送post数据
	handy::HttpResponse & httpClient::DELETE(const std::string &url,handy::HttpRequest &req) {
		return DoRequest("DELETE", url, req);
	}

	// 执行request
	handy::HttpResponse &httpClient::DoRequest(const std::string &method, const std::string &url, handy::HttpRequest &req) {
		isValidClient();
		req.method=method;
		req.headers["Host"] = host_+":"+std::to_string(port_);
		req.query_uri=url;
		handy::HttpResponse &res = client_.getResponse();
		events.loop_once(20);
		client_.sendRequest(req);
		while(!complate_ && isClientOK()){
			events.loop_once(timeout_);
		}
		return res;
	}

	httpClient::httpClient(const std::string &host, int port,int timeout):
		host_(host),
		port_(port),
		complate_(false),
		timeout_(timeout),
		client_(handy::HttpConnPtr(handy::TcpConn::createConnection(&events,host,port)))
	{
		client_->setReconnectInterval(-1);
		client_.onHttpMsg([this](const handy::TcpConnPtr &conn){ complate_ = true; });
	}

	bool httpClient::isClientOK() {
		switch (client_->getState()) {
			case handy::TcpConn::Invalid:
			case handy::TcpConn::Closed:
			case handy::TcpConn::Failed: return false;
			default: return true;
		}
	}

	void httpClient::isValidClient() {
		complate_ = false;
		switch (client_->getState()) {
			case handy::TcpConn::Invalid:
			case handy::TcpConn::Closed:
			case handy::TcpConn::Failed:
				{
					client_->closeNow();
					client_=handy::TcpConn::createConnection(&events,host_,port_);
					client_->setReconnectInterval(-1);
					client_.onHttpMsg([this](const handy::TcpConnPtr &conn){ complate_=true; });
					return;
				}
			default: return;
		}
	}

	httpClient::~httpClient(){
		events.exit();
		client_->close();
	}

} // namespace xbrother

