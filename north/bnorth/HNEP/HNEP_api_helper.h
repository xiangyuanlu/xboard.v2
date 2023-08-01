// 处理平台接口
#pragma once

#include <nlohmann/json.hpp>

#include "src/b_api_helper.h"

namespace xbrother {
namespace xboard {

class HNEPContext;

class HNEPApiHelper {
 public:
  void Init(HNEPContext* context);

  int HandleAdvanceAPI(const XnorthOption& option, const std::string& url, const std::string& params,
                       std::string& result);

 private:
  bool GetFixedOption(nlohmann::json& optionJson);

  bool GetGlobalOption(nlohmann::json& optionJson);

  bool SetDynamicOption(const XnorthOption& northOption, std::string& result);

  bool CheckUploadedFile(const XnorthOption& northOption, std::string& result);

  void GetClientOptions(std::string& result);

 private:
  BApiHelper m_baseHepler;
  HNEPContext* m_context{nullptr};
};

}  // namespace xboard
}  // namespace xbrother