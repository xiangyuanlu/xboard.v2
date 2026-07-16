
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

//#include "signal.h"

namespace xbrother {
namespace xboard {
struct Iecconfig {
  std::string xlsxPath;
  std::string cfgPath;
  std::string logPath;
  std::string temXlsxPath;
  std::string temCfgPath;
  std::string TCPport;
  XPACK(O(xlsxPath, cfgPath, logPath, temXlsxPath, temCfgPath, TCPport));
};

enum HTTP_METHOD {
  HTTP_GET,
  HTTP_POST,
  HTTP_DELETE,
  HTTP_PUT
};

struct ExcelLabel {
 public:
  constexpr static const char *Sheet_YC = "YC";
  constexpr static const char *Sheet_YX = "YX";
  constexpr static const char *Sheet_YK = "YK";
  constexpr static const char *Sheet_YT = "YT";
  constexpr static const char *Label_Num = "序号";                // A
  constexpr static const char *Label_LD = "LD";                   // B
  constexpr static const char *Label_LN = "LN";                   // C
  constexpr static const char *Label_INST = "INST";               // D
  constexpr static const char *Label_Ref = "reference";           // E
  constexpr static const char *Label_sAddr = "sAddr";             // F
  constexpr static const char *Label_ResourceID = "resource_id";  // G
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
  std::unordered_map<std::string, std::string> ref_link_map;  //监控单元告警与总告警关联map
  std::unordered_map<std::string, std::string> link_model_map;  //关联模式map
 public:
  IEC61850ResourceManager(/* args */);
  ~IEC61850ResourceManager();

  //解析映射表格文件
  bool ParseXlsx(const std::string &filepath);
  bool readSheet(OpenXLSX::XLWorksheet &sheet);
  //加载路径配置文件
  bool Loadconfig(const std::string& config_file);
  void setServerName(const std::string& name);
  void cleanData();
  std::string MakeString(const std::string &str);         //字符串替换
  static bool checkDataMap(const std::string &temFile);   //校验上传的映射文件是否有效
  static void getHeader(std::vector<std::string> &header);
  static bool checkSheet(const std::string &sheetName, OpenXLSX::XLDocument &doc);
  // bool check(std::string &temFile);  //校验临时文件有效,无效则删除
};

}  // namespace xboard

}  // namespace xbrother
