#include "resource.h"

namespace xbrother {
	namespace resource {

		BoardItem::BoardItem() {}
		BoardItem::BoardItem(IBoardItem & item) {
			resource_id = item.GetResourceID();
			name = item.GetName();
			board_type = item.GetBoardType();
			protocol = item.GetProtocol();
			is_collect = item.GetIsCollect();
			limit_interval = item.GetLimitInterval();
			transfer = item.GetTransfer();
			status_rule = item.GetStatusRule();
		}
		BoardItem::~BoardItem() {}
		std::string BoardItem::GetResourceID() { return resource_id; }
		std::string BoardItem::GetName() { return name; }
		std::string BoardItem::GetBoardType() { return board_type; }
		std::string BoardItem::GetProtocol() { return protocol; }
		int BoardItem::GetIsCollect() { return is_collect; }
		std::string BoardItem::GetLimitInterval() { return limit_interval; }
		std::string BoardItem::GetTransfer() { return transfer; }
		std::string BoardItem::GetStatusRule() { return status_rule; }

		BoardItems::BoardItems() {}
		BoardItems::~BoardItems() {}
		void BoardItems::GetBoardItems(std::vector<std::shared_ptr<IBoardItem>> &items) {
			items.clear();
			for (auto i = boards.begin(); i != boards.end(); i++) {
				std::shared_ptr<BoardItem> bi(new BoardItem(*i));
				items.push_back(bi);
			}
		}

		BoardItem4KE::BoardItem4KE() {}
		BoardItem4KE::BoardItem4KE(IBoardItem & item) {
			resource_id = item.GetResourceID();
			name = item.GetName();
			board_type = item.GetBoardType();
			protocol = item.GetProtocol();
			is_collect = item.GetIsCollect();
			limit_interval = item.GetLimitInterval();
			transfer = item.GetTransfer();
			status_rule = item.GetStatusRule();
		}
		BoardItem4KE::~BoardItem4KE() {}
		std::string BoardItem4KE::GetResourceID() { return resource_id; }
		std::string BoardItem4KE::GetName() { return name; }
		std::string BoardItem4KE::GetBoardType() { return board_type; }
		std::string BoardItem4KE::GetProtocol() { return protocol; }
		int BoardItem4KE::GetIsCollect() { return is_collect; }
		std::string BoardItem4KE::GetLimitInterval() { return limit_interval; }
		std::string BoardItem4KE::GetTransfer() { return transfer; }
		std::string BoardItem4KE::GetStatusRule() { return status_rule; }

		BoardItems4KE::BoardItems4KE() {}
		BoardItems4KE::~BoardItems4KE() {}
		void BoardItems4KE::GetBoardItems(std::vector<std::shared_ptr<IBoardItem>> &items) {
			items.clear();
			for (auto i = boards.begin(); i != boards.end(); i++) {
				std::shared_ptr<BoardItem> bi(new BoardItem(*i));
				items.push_back(bi);
			}
		}

	}
}

