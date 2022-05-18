#ifdef CAKE_INCLUDE_UTILS
#include "strings/x_replace.h"
#else
#include "pkg/util/strings/x_replace.h"
#endif

namespace xbrother {
	namespace util {

		std::string& ReplaceAll(std::string& str, const std::string& old_value, const std::string& new_value) {
			for (std::string::size_type pos(0); pos != std::string::npos; pos+=new_value.length()) {
				if ((pos = str.find(old_value, pos)) != std::string::npos) {
					str.replace(pos, old_value.length(), new_value);
				} else {
					break;
				}
			}
			return str;
		}

	} // namespace util
} // namespace xbrother
