
#pragma once

#include "soap_util.h"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>

namespace xbrother {
namespace xboard {

std::string GetCurrentTime(const char* format) {
  auto now = std::chrono::system_clock::now();
  auto now_c = std::chrono::system_clock::to_time_t(now);
  std::stringstream ss;
  ss << std::put_time(std::localtime(&now_c), format);
  return ss.str();
}

int GetTimeSpent(const std::string& timeStr, const char* format) {
  std::tm tm = {};
  std::istringstream ss(timeStr);
  ss >> std::get_time(&tm, format);
  auto time_point = std::chrono::system_clock::from_time_t(std::mktime(&tm));
  auto diff = std::chrono::system_clock::now() - time_point;
  return int(std::chrono::duration_cast<std::chrono::minutes>(diff).count());
}

}  // namespace xboard
}  // namespace xbrother