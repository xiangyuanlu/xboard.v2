#include "board_manager.h"
#include <memory>

#include "lib/log/log.h"
#include "resource/resource_helper.h"

namespace xbrother {
	namespace xboard {
		BoardManager::BoardManager() :
			resource_(xbrother::resource::ResourceHelper::getHelper().getResource()) {

			}

		BoardManager::~BoardManager() {

		}

		bool BoardManager::Init() {
			return true;
		}

		std::shared_ptr<BoardResource> BoardManager::GetBoardResource(const std::string &resourceID) {
			auto item = this->resource_->QueryBoardByResourceID(resourceID);
			if (item == nullptr) {
				return nullptr;
			}
			std::shared_ptr<BoardResource> board = std::make_shared<BoardResource>();
			board->ResourceID = resourceID;
			board->Protocol = item->Protocol();
			board->TransferParams = item->Transfer();
			return board;
		}

		void BoardManager::GetAllBoard(std::vector<std::shared_ptr<BoardResource>> &boards) {
			BoardItems items;
			int retry_count = 3;
			while (retry_count > 0) {
				if (resource_->GetAllBoards(items)) {
					break;
				}
				retry_count--;
				Errorf("GetAllBoard failed will retry(remain times=%d)", retry_count);
			}
			for (auto &info:items) {
				std::shared_ptr<BoardResource> board = std::make_shared<BoardResource>();
				board->ResourceID = info->ResourceID();
				board->Protocol = info->Protocol();
				board->TransferParams = info->Transfer();
				boards.push_back(board);
			}
		}

	} // namespace xboard
} // namespace xbrothe
