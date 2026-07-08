#include "internal/pkg/config/haconf.h"

#include <algorithm>

namespace xbrother {

namespace {

std::string NormalizeHaMode(std::string mode) {
  const char unicode_hyphen[] = "\xe2\x80\x90";  // U+2010 HYPHEN
  const char unicode_dash[] = "\xe2\x80\x94";    // U+2014 EM DASH
  auto replace_all = [&](const char* from, char to) {
    std::string::size_type pos = 0;
    const auto len = std::char_traits<char>::length(from);
    while ((pos = mode.find(from, pos)) != std::string::npos) {
      mode.replace(pos, len, 1, to);
      pos += 1;
    }
  };
  replace_all(unicode_hyphen, '-');
  replace_all(unicode_dash, '-');
  std::transform(mode.begin(), mode.end(), mode.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return mode;
}

}  // namespace

bool IsDisasterRecoveryHotStandbyMode(const std::string& mode) {
  return NormalizeHaMode(mode) == kHaModeDisasterRecoveryHotStandby;
}

}  // namespace xbrother
