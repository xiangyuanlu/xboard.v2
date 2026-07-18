#pragma once

#include <cerrno>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <limits>
#include <string>

inline bool ParseSnmpIntegerValue(const std::string& text, int64_t& result) {
  const std::size_t first = text.find_first_not_of(" \t\r\n");
  if (first == std::string::npos) return false;

  const std::size_t last = text.find_last_not_of(" \t\r\n");
  const std::string value = text.substr(first, last - first + 1);

  std::size_t prefix = 0;
  if (value[prefix] == '+' || value[prefix] == '-') {
    ++prefix;
  }

  int base = 10;
  if (value.size() >= prefix + 2 && value[prefix] == '0' &&
      (value[prefix + 1] == 'x' || value[prefix + 1] == 'X')) {
    base = 16;
    if (value.size() == prefix + 2) return false;
  }

  errno = 0;
  char* end = nullptr;
  const long long parsed = std::strtoll(value.c_str(), &end, base);
  if (errno == ERANGE || end == value.c_str() || *end != '\0') {
    return false;
  }

  result = static_cast<int64_t>(parsed);
  return true;
}

inline bool ParseSnmpTimestampToLocalDate(const std::string& text,
                                          std::string& result) {
  const std::size_t first = text.find_first_not_of(" \t\r\n");
  if (first == std::string::npos) return false;

  const std::size_t last = text.find_last_not_of(" \t\r\n");
  const std::string value = text.substr(first, last - first + 1);
  if (value.size() != 10 && value.size() != 13 && value.size() != 16 &&
      value.size() != 19) {
    return false;
  }

  for (const char ch : value) {
    if (!std::isdigit(static_cast<unsigned char>(ch))) return false;
  }

  errno = 0;
  char* end = nullptr;
  unsigned long long timestamp = std::strtoull(value.c_str(), &end, 10);
  if (errno == ERANGE || end == value.c_str() || *end != '\0') return false;

  switch (value.size()) {
    case 13:
      timestamp /= 1000;
      break;
    case 16:
      timestamp /= 1000000;
      break;
    case 19:
      timestamp /= 1000000000;
      break;
    default:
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
