#include "cm_http_ke.h"

#include "pkg/util/log/log.h"

namespace xbrother {
	namespace resource {

		CMHttpKE::CMHttpKE() :
			port_(6211),
			timeout_(30000),
			per_count_(1000),
			retry_times_(3),
			addr_("127.0.0.1"),
			list_uri_("/api/v3/link/board/list"),
			info_uri_("/api/v3/link/board"),
			count_uri_("/api/v3/link/board/count") {

			}

		CMHttpKE::~CMHttpKE() {

		}

		bool CMHttpKE::Init(std::unordered_map<std::string, std::string> &params) {
			if (params.find("port") != params.end()) {
				port_ = atoi(params.at("port").c_str());
				if (port_ <= 0) {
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

			if (params.find("count_uri") != params.end()) {
				count_uri_ = params.at("count_uri");
			}

			if (params.find("timeout") != params.end()) {
				timeout_ = atoi(params.at("timeout").c_str());
				if (timeout_ <= 0) {
					timeout_ = 30000;
				}
			}

			if (params.find("retry_times") != params.end()) {
				retry_times_ = atoi(params.at("retry_times").c_str());
				if (retry_times_ <= 0) {
					retry_times_ = 3;
				}
			}

			if (params.find("per_count") != params.end()) {
				per_count_ = atoi(params.at("per_count").c_str());
				if (per_count_ <= 0) {
					per_count_ = 2000;
				}
			}

			return true;
		}

		std::shared_ptr<IBoardItem> CMHttpKE::QueryBoardByResourceID(const std::string &resourceID) {
			if (resourceID.empty()) {
				Errorf("QueryBoardByResourceID resourceID empty");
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

			//访问xcmdb获取单个设备配置信息
			std::string info_json;
			int rem_retry = retry_times_;
			while (rem_retry > 0) {
				getInfo(resourceID, info_json);
				rem_retry--;
				if (!info_json.empty()) {
					break;
				}
			}

			if (info_json.empty()) {
				Errorf("get %s info failed(retry times=%d)", resourceID.c_str(), retry_times_);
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

		bool CMHttpKE::GetAllBoards(BoardItems &items) {
			//访问xcmdb获取全量设备配置信息
			std::string json_data;
			if (!getList(1, per_count_, json_data)) {
				Fatalf("get all boards failed");
				return false;
			}
			if (json_data.empty()) {
				Warnf("GetAllBoard data is empty");
				return true;
			}

			xpack::json::decode(json_data, items);
			return true;
		}

		void CMHttpKE::getInfo(const std::string &resourceID, std::string &info) {
			handy::HttpRequest req;
			xbrother::httpClient cmdbClient(addr_, port_, timeout_);

			auto resq = cmdbClient.GET(info_uri_ + "?resource_id=" + resourceID, req);
			Infof("get info %s  %s %s", req.method.c_str(), req.query_uri.c_str(), req.uri.c_str());
			if (resq.status != 200) {
				Errorf("%s get info failed http cmdb return %d", resourceID.c_str(), resq.status);
				return;
			}
			if (resq.body.empty()) {
				Errorf("%s get info failed http body is empty", resourceID.c_str());
				return;
			}

			info = resq.body;
		}

		bool CMHttpKE::getList(int num, int size, std::string &info) {
			handy::HttpRequest req;
			xbrother::httpClient cmdbClient(addr_, port_, timeout_);

			auto resp = cmdbClient.GET(list_uri_ + "?number=" + std::to_string(num) + "&size=" + std::to_string(size), req);
			Infof("get list %s  %s %s", req.method.c_str(), req.query_uri.c_str(), req.uri.c_str());
			if (resp.status != 200) {
				Errorf("GetAllBoards failed http cmdb return %d", resp.status);
				return false;
			}
			if (resp.body.empty()) {
				Errorf("GetAllBoards(%s) failed http body is empty", req.uri.c_str());
				return false;
			}

			info = resp.body;
			return true;
		}

		void CMHttpKE::AddBoard(const BoardItem &info) {//此接口对外提供，存在并发修改
			{
				std::lock_guard<std::mutex> lock(lock_);
				bis->boards.push_back(info);
			}
		}

		void CMHttpKE::DelBoard(const std::string &resource_id) {//此接口对外提供，存在并发修改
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

