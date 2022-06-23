#pragma once

#include <string>

#include "third_party/xpack/json.h"

namespace xbrother {

//文件配置
struct FileEngineConf {
  int spot_count;  //
  std::string compress_type;  //
  XPACK(O(spot_count, compress_type));
};

}  // namespace xbrother
