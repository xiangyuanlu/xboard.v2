#pragma once

#include <cerrno>
#include <cctype>
#include <cstdlib>
#include <ctime>
#include <limits>
#include <string>

namespace drivers {
namespace util {

enum class TimestampUnit {
  Seconds,
  Milliseconds,
  Microseconds,
  Nanoseconds,
};

inline bool TimestampToLocalDate(unsigned long long timestamp,
                                 TimestampUnit unit, std::string& result) {
  switch (unit) {
    case TimestampUnit::Milliseconds:
      timestamp /= 1000;
      break;
    case TimestampUnit::Microseconds:
      timestamp /= 1000000;
      break;
    case TimestampUnit::Nanoseconds:
      timestamp /= 1000000000;
      break;
    case TimestampUnit::Seconds:
      break;
  }

  if (timestamp >
      static_cast<unsigned long long>(std::numeric_limits<time_t>::max())) {
    return false;
  }

  const time_t seconds = static_cast<time_t>(timestamp);
  std::tm localTime{};
  if (localtime_r(&seconds, &localTime) == nullptr) return false;

  char dateTime[32] = {};
  if (std::strftime(dateTime, sizeof(dateTime), "%y-%m-%d %H:%M:%S",
                    &localTime) == 0) {
    return false;
  }

  result = dateTime;
  return true;
}

inline bool TimestampToLocalDate(const std::string& text, TimestampUnit unit,
                                 std::string& result) {
  const std::size_t first = text.find_first_not_of(" \t\r\n");
  if (first == std::string::npos) return false;

  const std::size_t last = text.find_last_not_of(" \t\r\n");
  const std::string value = text.substr(first, last - first + 1);

  for (const char ch : value) {
    if (!std::isdigit(static_cast<unsigned char>(ch))) return false;
  }

  errno = 0;
  char* end = nullptr;
  unsigned long long timestamp = std::strtoull(value.c_str(), &end, 10);
  if (errno == ERANGE || end == value.c_str() || *end != '\0') return false;

  return TimestampToLocalDate(timestamp, unit, result);
}

inline bool TimestampToLocalDate(const std::string& text,
                                 std::string& result) {
  const std::size_t first = text.find_first_not_of(" \t\r\n");
  if (first == std::string::npos) return false;

  const std::size_t last = text.find_last_not_of(" \t\r\n");
  const std::size_t size = last - first + 1;

  TimestampUnit unit;
  switch (size) {
    case 10:
      unit = TimestampUnit::Seconds;
      break;
    case 13:
      unit = TimestampUnit::Milliseconds;
      break;
    case 16:
      unit = TimestampUnit::Microseconds;
      break;
    case 19:
      unit = TimestampUnit::Nanoseconds;
      break;
    default:
      return false;
  }

  return TimestampToLocalDate(text.substr(first, size), unit, result);
}

}  // namespace util
}  // namespace drivers
