#include <cstring>

#include "x_format.h"

namespace xbrother {
	namespace util {

		std::string UnixTime2Str(time_t timestamp, const std::string &format) {
			char buf[20] = {0};
			::tm tm_time;
			localtime_r(&timestamp, &tm_time);
			strftime(buf, sizeof(buf), format.c_str(), &tm_time);
			return buf;
		}

		time_t Str2UnixTime(const std::string &timeStr, const std::string &format) {
			struct tm tm;
			memset(&tm, 0, sizeof(tm));
			sscanf(timeStr.c_str(), format.c_str(),
					&tm.tm_year, &tm.tm_mon, &tm.tm_mday,
					&tm.tm_hour, &tm.tm_min, &tm.tm_sec);
			tm.tm_year -= 1900;
			tm.tm_mon--;
			return mktime(&tm);
		}

		time_t OffsetTimeFromZero(time_t timestamp) {
			return (timestamp + 8 * 3600) % 86400;
		}

	} // namespace util
} // namespace xbrother
