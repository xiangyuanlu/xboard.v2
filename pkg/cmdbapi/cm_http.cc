#include "cm_http.h"
#include "pkg/util/net/http/http_client/http_client.h"
#include "third_party/handy/handy/handy.h"
#include "pkg/util/log/log.h"

namespace xbrother {
	namespace resource {

		CMHttp::CMHttp() :
			port_(80),
			addr_("127.0.0.1"),
			list_uri_("/api/v3/xboard/device/list"),
			info_uri_("/api/v3/xboard/device/info"),
			timeout_(30000),
			retry_times_(3) {

			}

		CMHttp::~CMHttp() {

		}

		bool CMHttp::Init(const std::unordered_map<std::string, std::string> &params) {
			if (params.find("port") != params.end()) {
				port_ = atoi(params.at("port").c_str());
				if (port_ == 0) {
					port_ = 80;
				}
			}

			if (params.find("ip") != params.end()) {
				addr_ = params.at("ip");
			}

			if (params.find("list_uri") != params.end()) {
				list_uri_ = params.at("list_uri");
			}

			if (params.find("info_uri") != params.end()) {
				info_uri_ = params.at("info_uri");
			}

			if (params.find("timeout") != params.end()) {
				timeout_ = atoi(params.at("timeout").c_str());
				if (timeout_ == 0) {
					timeout_ = 30000;
				}
			}

			if (params.find("retry_times") != params.end()) {
				retry_times_ = atoi(params.at("retry_times").c_str());
				if (retry_times_ == 0) {
					retry_times_ = 3;
				}
			}

			return true;
		}

		std::shared_ptr<BoardItem> CMHttp::QueryBoardByResourceID(const std::string &resourceID) {
			if (resourceID.empty()) {
				Error("QueryBoardByResourceID resourceID empty");
				return nullptr;
			}

			//返回设备对应配置信息
			if (resourceID[0] == 'd') {
				for (auto i = bis->boards.begin(); i != bis->boards.end(); i++) {
					if (i->resource_id == resourceID) {
						return i;
					}
				}
				return nullptr;
			}

			//访问xweb获取单个设备配置信息
			std::string info_json;
			int rem_retry = retry_times_;
			while (rem_retry > 0) {
				getInfo(resourceID, info_json);
				rem_retry --;
				if (!info_json.empty()) {
					break;
				}
			}

			if (info_json.empty()) {
				Error("QueryBoardByResourceID getInfo from cmdb empty");
				return nullptr;
			}

			//将配置信息转成结构
			std::shared_ptr<BoardItem> bi(new BoardItem);
			xpack::json::decode(info_json, *bi);
			if (bi->resource_id != resourceID) {
				Error("QueryBoardByResourceID cmdb resourceID wrong");
				return nullptr;
			}

			return bi;
		}

		bool CMHttp::GetAllBoards(BoardItems &items) {
			handy::HttpRequest req;
			xbrother::httpClient cmdbClient(addr_, port_, timeout_);

			//访问xweb获取所有设备配置信息
			auto resq = cmdbClient.GET(list_uri_, req);
			if (resq.status != 200) {
				Errorf("GetAllBoards failed http cmdb return %d", resq.status);
				return false;
			}
			if (resq.body.empty()) {
				Errorf("GetAllBoards failed http body is empty");
				return false;
			}

			xpack::json::decode(resq.body, items);
			return true;
		}

		void CMHttp::getInfo(const std::string &resourceID, std::string &info) {
			handy::HttpRequest req;
			xbrother::httpClient cmdbClient(addr_, port_, timeout_);

			//访问xweb获取单个设备配置信息
			auto resq = cmdbClient.GET(info_uri_ + "?resource_id=" + resourceID, req);
			if (resq.status != 200) {
				Errorf("%s get info failed http cmdb return %d", resourceID.c_str(), resq.status);
				return ;
			}
			if (resq.body.empty()) {
				Errorf("%s get info failed http body is empty", resourceID.c_str());
				return ;
			}

			info = resq.body;
		}

		void CMHttp::AddBoard(const BoardItem &info) {//此接口对外提供，存在并发修改
			{
				std::lock_guard<std::mutex> lock(lock_);
				bis->boards.push_back(info);
			}
		}

		void CMHttp::DelBoard(const std::string &resource_id) {//此接口对外提供，存在并发修改
			std::lock_guard<std::mutex> lock(lock_);
			for (auto itr = bis->boards.begin(); itr != bis->boards.end(); ++itr) {
				if (itr->resource_id == resource_id) {
					bis->boards.erase(itr);
					break;
				}
			}
		}

	} // namespace resource
} // namespace xbrother
