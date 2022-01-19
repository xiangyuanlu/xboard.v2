#include <unistd.h>

#include "pkg/cmdbapi/cmjson.h"

#include "pkg/error/error_code.h"

namespace xbrother {
	namespace resource {

		Cmjson::Cmjson() {
		}

		Cmjson::~Cmjson() {
		}

		//初始化配置文件
		int Cmjson::Init(const std::unordered_map<std::string, std::string> &params) {
			if (params.find("path") == params.end()) {
				return NOT_EXIST_ERROR;
			}

			path_ = params.at("path");
			if (access(path_.c_str(), F_OK) == 0) {
				return SUCCESS_X;
			}
			return UNKNOW_ERROR;
		}

		int Cmjson::Init(const std::string &path, const std::string &ip, int port, int retry_times,
				int timeout, int per_count, const std::string &list_uri,
				const std::string &info_uri, const std::string &count_uri) {
			if (path.empty()) {
				return PARAMS_ERROR;
			}

			path_ = path;
			if (access(path_.c_str(), F_OK) == 0) {
				return SUCCESS_X;
			}
			return UNKNOW_ERROR;
		}

		std::shared_ptr<IBoardItem> Cmjson::QueryBoardByResourceID(const std::string &resourceID) {
			//json转结构体
			std::shared_ptr<BoardItems> bis = std::make_shared<BoardItems>();
			xpack::json::decode_file(path_, *bis);

			//没有设备
			if (bis->boards.empty()) {
				return nullptr;
			}

			//找到对应测点ID的设备
			for (auto i = bis->boards.begin(); i != bis->boards.end(); i++) {
				if (i->resource_id == resourceID) {
					return std::make_shared<BoardItem>(*i);
				}
			}

			return nullptr;
		}

		int Cmjson::GetAllBoards(std::shared_ptr<IBoardItems> &items) {
			//json转结构体
			std::shared_ptr<BoardItems> bis = std::make_shared<BoardItems>();
			xpack::json::decode_file(path_, *bis);

			//直接返回
			items = bis;
			return SUCCESS_X;
		}

		void Cmjson::AddBoard(IBoardItem &info) {
		}

		void Cmjson::DelBoard(const std::string &resource_id) {
		}

	} // namespace resource
} // namespace xbrother
