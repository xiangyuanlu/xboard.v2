
		bool CollectApp::checkAuth(const std::unordered_map<std::string, std::string> &params) {
			std::string ip = "127.0.0.1";
			int port = 80;
			int timeout = 10000;
			if (params.find("ke") != params.end()) {
				return true;
			}
			std::string uri = "/api/v2/system/authorization";
			if (params.find("ip") != params.end()) {
				ip = params.at("ip");
			}
			if (params.find("uri") != params.end()) {
				uri = params.at("uri");
			}
			if (params.find("port") != params.end()) {
				port = atoi(params.at("port").c_str());
			}
			if (params.find("timeout") != params.end()) {
				timeout = atoi(params.at("timeout").c_str());
			}
			try {
				handy::HttpRequest req;
				xbrother::httpClient cmdbClient(ip, port, timeout);
				auto resq = cmdbClient.GET(uri, req);
				if (resq.status != 200) {
					Errorf("check auth failed return %d", resq.status);
					return false;
				}
				if (resq.body.empty()) {
					Errorf("check auth failed body is empty");
					return false;
				}
				Poco::JSON::Parser parser;
				parser.parse(resq.body);
				if (parser.result().type() != typeid(Poco::JSON::Object::Ptr)) {
					Errorf("check auth failed body is error: %s", resq.body.c_str());
					return false;
				}
				Poco::JSON::Object::Ptr obj = parser.result().extract<Poco::JSON::Object::Ptr>();
				if (obj->size() == 0) {
					Errorf("check auth failed body is error: %s", resq.body.c_str());
					return false;
				}
				Poco::JSON::Object::Ptr data_obj = obj->get("data").extract<Poco::JSON::Object::Ptr>();
				if (data_obj->get("status").isEmpty()) {
					Errorf("check auth failed body is error: %s", resq.body.c_str());
					return false;
				}
				if (data_obj->get("status") != 1) {
					Errorf("check auth failed body is error: %s", resq.body.c_str());
					return false;
				}
				Infof("check auth success : %s", resq.body.c_str());
				return true;
			} catch (...) {
				Errorf("check auth failed");
			}
			return false;
		}

