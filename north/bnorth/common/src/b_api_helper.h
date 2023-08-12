
#pragma once

#include <nlohmann/json.hpp>

#include "b_conf.h"
#include "internal/pkg/proto/north/north.pb.h"

namespace xbrother {
namespace xboard {

using internal::pkg::proto::north::XnorthOption;

class BApiHelper {
 public:
  void Init(BCommonConf* commonConf) { m_commonConf = commonConf; }

  static void AdvancedSuccess(std::string& body);

  static void AdvancedError(std::string& body);

  static nlohmann::json GetSuccessMsg();

  int HandleBaseAPI(const XnorthOption& option, const std::string& url, const std::string& params, std::string& result);

  bool CheckUploadedFile(const std::string& commitedName, const std::string& targetName, const char* defaultName);

 private:
  int LoadCfgFileContent(const std::string& fileName, std::string& result);

  int SetCommandArg(const std::string& dirPath, const std::string& commandArgs);

  void GetDebugConfig(std::string& result);

 private:
  BCommonConf* m_commonConf{nullptr};  //平台配置指针
};

}  // namespace xboard
}  // namespace xbrother