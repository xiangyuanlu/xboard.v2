#include "x_format.h"

#include <cstring>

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
  sscanf(timeStr.c_str(), format.c_str(), &tm.tm_year, &tm.tm_mon, &tm.tm_mday, &tm.tm_hour, &tm.tm_min, &tm.tm_sec);
  tm.tm_year -= 1900;
  tm.tm_mon--;
  return mktime(&tm);
}

time_t OffsetTimeFromZero(time_t timestamp) { return (timestamp + 8 * 3600) % 86400; }
int FastSecondToDate(const time_t &unix_sec, struct tm *tm, int time_zone) {
  static const int kHoursInDay = 24;
  static const int kMinutesInHour = 60;
  static const int kDaysFromUnixTime = 2472632;
  static const int kDaysFromYear = 153;
  static const int kMagicUnkonwnFirst = 146097;
  static const int kMagicUnkonwnSec = 1461;
  tm->tm_sec = unix_sec % kMinutesInHour;
  int i = (unix_sec / kMinutesInHour);
  tm->tm_min = i % kMinutesInHour;  // nn
  i /= kMinutesInHour;
  tm->tm_hour = (i + time_zone) % kHoursInDay;  // hh
  tm->tm_mday = (i + time_zone) / kHoursInDay;
  int a = tm->tm_mday + kDaysFromUnixTime;
  int b = (a * 4 + 3) / kMagicUnkonwnFirst;
  int c = (-b * kMagicUnkonwnFirst) / 4 + a;
  int d = ((c * 4 + 3) / kMagicUnkonwnSec);
  int e = -d * kMagicUnkonwnSec;
  e = e / 4 + c;
  int m = (5 * e + 2) / kDaysFromYear;
  tm->tm_mday = -(kDaysFromYear * m + 2) / 5 + e + 1;
  tm->tm_mon = (-m / 10) * 12 + m + 2;
  tm->tm_year = b * 100 + d - 6700 + (m / 10);
  return 0;
}

}  // namespace util
}  // namespace xbrother
