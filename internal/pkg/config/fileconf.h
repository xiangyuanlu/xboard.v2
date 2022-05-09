#pragma once

#include <string>

#include "third_party/xpack/json.h"

namespace xbrother {

//文件配置
struct FileConf {
  std::string path;  //文件路径

  XPACK(O(path));
};

}  // namespace xbrother
