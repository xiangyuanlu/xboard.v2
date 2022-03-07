#pragma once

#include <string>
#include <unordered_map>
#include <vector>

namespace xbrother {
	namespace util {

		void SplitString(const std::string &src, const std::string &delimiter, std::vector<std::string> &v);

		void SplitStringToMap(const std::string &src, const std::string &first, const std::string &second, std::unordered_map<std::string, std::string> &kv);

		std::string GetDeviceIDByResourceID(const std::string resource_id);

	} // namespace util
} // namespace xbrother
