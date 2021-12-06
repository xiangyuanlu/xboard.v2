#include <unistd.h>

#include "cmjson.h"

namespace xbrother {
	namespace resource {

		Cmjson::Cmjson() {
		}

		Cmjson::~Cmjson() {
		}

		//初始化配置文件
		bool Cmjson::Init(const std::unordered_map<std::string, std::string> &params) {
			if (params.find("path") == params.end()) {
				return false;
			}

			path_ = params.at("path");
			if ( access(path_.c_str(), F_OK) == 0) {
				return true;
			}
			return false;
		}

		std::shared_ptr<IBoardItem> Cmjson::QueryBoardByResourceID(const std::string &resourceID) {
			//json转结构体
			std::shared_ptr<BoardItems> bis(new BoardItems);
			xpack::json::decode_file(path_, *bis);
			
			//没有设备
			if (bis->boards.empty()) {
				return nullptr;
			}

			//找到对应测点ID的设备
			for (auto i = bis->boards.begin(); i != bis->boards.end(); i++) {
				if (i->resource_id == resourceID) {
					std::shared_ptr<BoardItem> bi(new BoardItem(*i));
					return bi;
				}
			}

			return nullptr;
		}

		bool Cmjson::GetAllBoards(std::shared_ptr<IBoardItems> &items) {
			//json转结构体
			std::shared_ptr<BoardItems> bis(new BoardItems);
			xpack::json::decode_file(path_, *bis);

			//直接返回
			items = bis;
			return true;
		}

		void Cmjson::AddBoard(IBoardItem &info) {

		}

		void Cmjson::DelBoard(const std::string &resource_id) {

		}

	} // namespace resource
} // namespace xbrothe 
