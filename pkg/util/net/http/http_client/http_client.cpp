#include "http_client.h"

namespace  xbrother{

	HttpResponse &httpClient::GET(const std::string &url, handy::HttpRequest &req) {
		isValidClient();
		//GET /test HTTP/1.1\n\nHost: 127.0.0.1:8000\r\nConnection: Keep-Alive\r\nContent-Length: 5\r\n\r\nhello
		req.method="GET";
		req.query_uri=url;
		req.headers["Host"] = host_+":"+std::to_string(port_);
		events.loop_onceWait(20);
		client_.sendRequest(req);
		int state =1;
		while(!complate_ && isClientOK() &&state !=0){
			state = events.loop_onceWait(timeout_);
		}
		handy::HttpResponse &res = client_.getResponse();
		return res;
	}

	//发送post数据
	HttpResponse &httpClient::POST(const string &url,handy::HttpRequest &req) {
		isValidClient();
		req.method="POST";
		req.headers["Host"] = host_+":"+std::to_string(port_);
		req.query_uri=url;
		HttpResponse &res = client_.getResponse();
		events.loop_onceWait(20);
		client_.sendRequest(req);
		int state =1;
		while(!complate_ && isClientOK() &&state !=0){
			state = events.loop_onceWait(timeout_);
		}
		return res;
	}

	//发送post数据
	HttpResponse & httpClient::DELETE(const string &url,handy::HttpRequest &req) {
		return DoRequest("DELETE", url, req);
	}

	// 执行request
	HttpResponse &httpClient::DoRequest(const string &method, const string &url, handy::HttpRequest &req) {
		isValidClient();
		req.method=method;
		req.headers["Host"] = host_+":"+std::to_string(port_);
		req.query_uri=url;
		HttpResponse &res = client_.getResponse();
		events.loop_onceWait(20);
		client_.sendRequest(req);
		int state =1;
		while(!complate_ && isClientOK() && state !=0){
			state = events.loop_onceWait(timeout_);
		}
		return res;
	}

}

