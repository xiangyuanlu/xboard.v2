#pragma once

#include <string>
#include <unordered_map>

#include "pkg/cmdbapi/resource.h"

namespace xbrother {
	namespace resource {

		class Cmjson : public IResource {
			public:
				Cmjson();

				~Cmjson();

				int Init(const std::unordered_map<std::string, std::string> &params) override;
				int Init(const std::string &path, const std::string &ip, int port, int retry_times,
						int timeout, int per_count, const std::string &list_uri,
						const std::string &info_uri, const std::string &count_uri) override;

				std::shared_ptr<IBoardItem> QueryBoardByResourceID(const std::string &resourceID) override;

				int GetAllBoards(std::shared_ptr<IBoardItems> &items) override;

				void AddBoard(IBoardItem &info) override;

				void DelBoard(const std::string &resource_id) override;

			private:
				std::string path_;
		};

	} // namespace resource
} // namespace xbrother
