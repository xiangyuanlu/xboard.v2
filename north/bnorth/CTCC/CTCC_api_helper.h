// 处理平台接口
#pragma once

#include <nlohmann/json.hpp>

#include "src/b_api_helper.h"

namespace xbrother {
namespace xboard {

class CTCCContext;

class CTCCApiHelper {
 public:
  int HandleAdvanceAPI(const XnorthOption& option, const std::string& url, const std::string& params,
                       std::string& result);

  void Init(BCommonConf* commonConf) { return m_baseHepler.Init(commonConf); }

  void SetContext(CTCCContext* context) { m_context = context; }

 private:
  bool GetFixedOption(nlohmann::json& optionJson);

  bool GetGlobalOption(nlohmann::json& optionJson);

  bool SetDynamicOption(const XnorthOption& northOption, std::string& result);

  bool CheckUploadedFile(const XnorthOption& northOption, std::string& result);

  void GetClientOptions(std::string& result);

 private:
  BApiHelper m_baseHepler;
  CTCCContext* m_context{nullptr};
};

}  // namespace xboard
}  // namespace xbrother