//
// Created by zhangyongchang on 2020/3/6.
//

#include "http_api_app.h"

#include <exception>

#include "lib/util/config.h"
#include "lib/log/log.h"
#include "lib/types/error_code.h"

namespace xbrother {
	namespace xboard {

		HttpApiApp::HttpApiApp() :
			context_(nullptr) {

			}

		HttpApiApp::~HttpApiApp() {
			Stop();
		}

		bool HttpApiApp::Init(const std::shared_ptr<IAppContext> &context) {
			context_ = context;
			if (context_ == nullptr) {
				return false;
			}
			xbrother::util::Config cfg;
			std::unordered_map<std::string, std::string> params;
			context_->GetConfig("api", params);
			if (!cfg.Init(params["conf"])) {
				return false;
			}
			std::string server_ip = "0.0.0.0";
			int server_port = 6100;

			params.clear();
			cfg.GetModule("interface_manager", params);
			if (params.find("ip") != params.end()) {
				server_ip = params.at("ip");
			}
			if (params.find("port") != params.end()) {
				server_port = atoi(params.at("port").c_str());
				if (server_port == 0) {
					server_port = 6100;
				}
			}
			Infof("http server(ip=%s,port=%d)", server_ip.c_str(), server_port);
			server_ = std::make_shared<httpHandyServer>(server_ip, server_port);

			//add uri router
			std::vector<std::string> uri_list;
			cfg.GetList("interface_manager", "get_uri", uri_list);
			for (auto &item:uri_list) {
				server_->addRoute(item, "GET", std::bind(&HttpApiApp::get, this, std::placeholders::_1));
				Debugf("uri add router %s", item.c_str());
			}
			uri_list.clear();
			cfg.GetList("interface_manager", "post_uri", uri_list);
			for (auto &item:uri_list) {
				server_->addRoute(item, "POST", std::bind(&HttpApiApp::post, this, std::placeholders::_1));
				Debugf("uri add router %s", item.c_str());
			}
			uri_list.clear();
			cfg.GetList("interface_manager", "delete_uri", uri_list);
			for (auto &item:uri_list) {
				server_->addRoute(item, "DEL", std::bind(&HttpApiApp::del, this, std::placeholders::_1));
				Debugf("uri add router %s", item.c_str());
			}

			return true;
		}

		bool HttpApiApp::Start() {
			if (server_ == nullptr) {
				return false;
			}
			server_->start();
			return true;
		}

		bool HttpApiApp::Stop() {
			if (server_ != nullptr) {
				server_->stop();
			}
		}

		std::string HttpApiApp::GetName() {
			return "http api";
		}

		std::string HttpApiApp::GetVersion() {
			return "0.0.1";
		}

		void HttpApiApp::get(const handy::HttpConnPtr &conn) {
			Poco::JSON::Object resp_json;
			std::string err_msg;
			int ret = UNKNOW_ERROR;
			try {
				auto req = conn.getRequest();
				Debugf("http api %s %s", req.uri.c_str(), req.query_uri.c_str());
				ret = context_->CallApi(req.uri, req.args, resp_json, err_msg);
				if (ret == SUCCESS_X) {
					return sendOK(conn, resp_json);
				}
			} catch (std::exception &e) {
				Errorf("http api get exception: %s", e.what());
			} catch (...) {

			}
			sendERROR(conn, ret, err_msg);
		}

		void HttpApiApp::post(const handy::HttpConnPtr &conn) {
			Poco::JSON::Object resp_json;
			std::string err_msg;
			int ret = UNKNOW_ERROR;
			try {
				Poco::JSON::Parser json_parser;
				auto req = conn.getRequest();
				auto result = json_parser.parse(conn.getRequest().body);
				if (result.type() == typeid(Poco::JSON::Object::Ptr)) {
					auto data = result.extract<Poco::JSON::Object::Ptr>();
					if (!data.isNull()) {
						ret = context_->CallApi(req.uri, *data, resp_json, err_msg);
					}
				}
				if (ret == SUCCESS_X) {
					return sendOK(conn, resp_json);
				}
			} catch (std::exception &e) {
				Errorf("http api post exception: %s", e.what());
			} catch (...) {

			}
			sendERROR(conn, ret, err_msg);
		}

		void HttpApiApp::del(const handy::HttpConnPtr &conn) {
			Poco::JSON::Object resp_json;
			std::string err_msg;
			int ret = UNKNOW_ERROR;
			try {
				auto req = conn.getRequest();
				ret = context_->CallApi(req.uri, req.args, resp_json, err_msg);
				if (ret == SUCCESS_X) {
					return sendOK(conn, resp_json);
				}
			} catch (std::exception &e) {
				Errorf("http api get exception: %s", e.what());
			} catch (...) {

			}
			sendERROR(conn, ret, err_msg);
		}

		void HttpApiApp::sendOK(const handy::HttpConnPtr &conn, const Poco::JSON::Object &resp_data) {
			std::string uri;
			try {
				Poco::JSON::Object content;
				uri = conn.getRequest().uri;
				content.set("error_code", "00");
				content.set("error_msg", "success");

				// test status
				if (uri == "/test" || uri == "/status" || uri.find("/offline_sync") != std::string::npos) {
					if (!resp_data.get("data").isEmpty()) {
						content.set("data", resp_data.get("data"));
					}
				} else {
					content.set("data", resp_data);
				}

				std::stringstream ss;
				content.stringify(ss, 2);
				conn.getResponse().body = handy::Slice(ss.str());
				conn.sendResponse();
			} catch (...) {
				Errorf("http api send response err: %s", uri.c_str());
			}
		}

		void HttpApiApp::sendERROR(const handy::HttpConnPtr &conn, int ret, const std::string &err_msg) {
			std::string uri;
			try {
				uri = conn.getRequest().uri;
				Errorf("http api %s :%d", uri.c_str(), ret);
				if (ret == REGISTERED_ERROR) {
					conn.getResponse().setStatus(404, "Not Found");
				} else if (ret == UNKNOW_ERROR) {
					conn.getResponse().setStatus(500, "Internal Server Error");
				} else if (ret == PARAMS_ERROR) {
					conn.getResponse().setStatus(400, "Bad Request");
				} else if (ret == NOT_EXIST_ERROR) {
					conn.getResponse().setStatus(204, "No Content");
				} else {
					Poco::JSON::Object content;

					content.set("error_code", std::to_string(ret));
					content.set("error_msg", err_msg);

					std::stringstream ss;
					content.stringify(ss, 2);
					conn.getResponse().body = handy::Slice(ss.str());
				}
				conn.sendResponse();
			} catch (...) {
				Errorf("http api send response err: %s", uri.c_str());
			}
		}
	} //xboard
} //xbrother
