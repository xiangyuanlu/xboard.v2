#pragma once

#include <string>
#include <memory>
#include <vector>

#include "resource/resource.h"

using namespace xbrother::resource;

namespace xbrother {
	namespace xboard {
		struct BoardResource {
			std::string ResourceID;
			std::string TransferParams;
			std::string Protocol;
		};

		class BoardManager {
			public:
				BoardManager();

				~BoardManager();

				bool Init();

				std::shared_ptr<BoardResource> GetBoardResource(const std::string &resourceID);

				void GetAllBoard(std::vector<std::shared_ptr<BoardResource>> &boards);

			private:
				std::shared_ptr<IResource> resource_;
		};
	} // namespace xboard
} //namespace xbrother
