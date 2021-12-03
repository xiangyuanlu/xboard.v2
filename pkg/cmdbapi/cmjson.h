#pragma once

#include <string>
#include <unordered_map>

#include "resource.h"

namespace xbrother {
	namespace resource {

		class Cmjson : public IResource {
			public:
				Cmjson();

				~Cmjson();

				bool Init(const std::unordered_map<std::string, std::string> &params);

				std::shared_ptr<BoardItem> QueryBoardByResourceID(const std::string &resourceID) override;

				bool GetAllBoards(BoardItems &items) override;

				void AddBoard(const BoardItem &info) override;

				void DelBoard(const std::string &resource_id) override;

			private:
				std::string path_;
		};

	} // namespace resource
} // namespace xbrothe 
