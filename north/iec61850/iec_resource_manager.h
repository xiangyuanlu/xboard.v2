
#pragma once
#include <time.h>

#include <atomic>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "OpenXLSX.hpp"
#include "internal/pkg/config/envconf.h"
#include "internal/pkg/util/valuetrans.h"
#include "north_define.h"
#include "pkg/util/log/log.h"
//#include "signal.h"

namespace xbrother {
namespace xboard {
struct Iecconfig {
  std::string xlsx_path;
  std::string cfg_path;
  std::string log_path;
  std::string TCPport;
  XPACK(O(xlsx_path, cfg_path, log_path, TCPport));
};

class IEC61850ResourceManager {
 private:
 std::string serverName;
 public:
  std::shared_ptr<Iecconfig> cfg;
  //映射表
  std::vector<std::unordered_map<std::string, std::string>>
      ref_resource_map;  //数据引用对应resourceID，数据引用唯一
  std::vector<std::map<std::string, std::vector<std::string>>>
      resource_ref_map;  // resourceID对应数据引用，多个数据引用数据来源可能是同一个测点
  std::unordered_map<std::string, bool>
      ref_symbol_map;  //遥信量符号是否取反，AU02南向设备正常为1，61850里告警为1
  std::unordered_map<std::string, std::string>
      ref_link_map;  //监控单元告警与总告警关联map
  std::unordered_map<std::string, std::string> link_model_map;  //关联模式map
 public:
  IEC61850ResourceManager(/* args */);
  ~IEC61850ResourceManager();

  //解析映射表格文件
  bool ParseXlsx(const std::string& filepath);
  bool readSheet(OpenXLSX::XLWorksheet& sheet);
  //字符串替换
  std::string MakeString(const std::string& str);
  //加载路径配置文件
  bool Loadconfig(const std::string& config_file);
  void setServerName(const std::string& name);
};

}  // namespace xboard

}  // namespace xbrother
