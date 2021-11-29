//
// Created by zhangyongchang on 2020/2/18.
//

#include "x_format.h"

namespace xbrother {
namespace util {

std::string NowTimeF() {
  char buf[20] = {0};
  ::time_t timestamp = time(nullptr);
  ::tm tm_time;
  localtime_r(&timestamp, &tm_time);
  strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm_time);

  return buf;
}

} // namespace util
} // namespace xbrother