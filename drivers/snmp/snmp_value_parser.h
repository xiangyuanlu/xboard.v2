#pragma once

#include <cerrno>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <limits>
#include <string>

#include "timestamp.h"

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
  return drivers::util::TimestampToLocalDate(text, result);
}
