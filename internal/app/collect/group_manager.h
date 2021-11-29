#pragma once

#include <string>
#include <vector>
#include <memory>
#include <unordered_map>

namespace xbrother {
	namespace xboard {
		struct RuleInfo {
			unsigned char mode;
			std::vector<std::string> keys;
		};

		class GroupManager {
			public:
				GroupManager();

				~GroupManager();

				bool Init(const std::string &filePath);

				bool GetGroupID(const std::string &transferParam, const std::string &resourceID, std::string &groupID);

			private:
				std::unordered_map<std::string, std::shared_ptr<RuleInfo>> rules_;
		};
	} //namespace xbrother
} //namespace xboard
