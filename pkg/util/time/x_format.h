#pragma once

#include <time.h>

#include <string>

namespace xbrother {
namespace util {

//时间戳 转 标准时间格式
std::string UnixTime2Str(time_t timestamp, const std::string &format);

//标准时间格式 转 时间戳
time_t Str2UnixTime(const std::string &timeStr, const std::string &format);

//根据时间戳计算相对于当日零点的偏移
time_t OffsetTimeFromZero(time_t timestamp);
int FastSecondToDate(const time_t &unix_sec, struct tm *tm, int time_zone);
}  // namespace util
}  // namespace xbrother
