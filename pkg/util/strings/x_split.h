#pragma once

#include <string>
#include <unordered_map>
#include <vector>

namespace xbrother {
	namespace util {
		void SplitString(const std::string &src, char delimiter, bool oneFlag, std::vector<std::string> &v);

		void
			SplitStringToMap(const std::string &src, char first, char second, std::unordered_map<std::string, std::string> &kv);
	} // namespace util
} // namespace xbrother
