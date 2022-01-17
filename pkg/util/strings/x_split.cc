#include "pkg/util/strings/x_split.h"

namespace xbrother {
	namespace util {
		void SplitString(const std::string &src, char delimiter, bool oneFlag, std::vector<std::string> &v) {
			std::string::size_type pos1, pos2;
			size_t len = src.length();
			pos2 = src.find(delimiter);
			if (std::string::npos == pos2) {
				v.push_back(src);
				return;
			}
			pos1 = 0;
			while (std::string::npos != pos2) {
				v.emplace_back(src.substr(pos1, pos2 - pos1));
				pos1 = pos2 + 1;
				if (oneFlag) {
					break;
				}
				pos2 = src.find(delimiter, pos1);
			}
			if (pos1 != len) {
				v.emplace_back(src.substr(pos1));
			}
		}

		void SplitStringToMap(const std::string &src, char first, char second, std::unordered_map<std::string, std::string> &kv) {
				std::vector<std::string> split_first, split_second;

				SplitString(src, first, false, split_first);
				for (auto &i:split_first) {
					if (!split_second.empty()) {
						split_second.erase(split_second.begin(), split_second.end());
					}
					SplitString(i, second, true, split_second);
					if (split_second.size() == 1) {
						kv[i] = split_second[0];
					} else if (split_second.size() == 2) {
						kv[split_second[0]] = split_second[1];
					}
				}
			}
	} // namespace util
} // namespace xbrother
