
#pragma once

#include "b_conf.h"
#include "internal/pkg/proto/north/north.pb.h"

namespace xbrother {
namespace xboard {

using internal::pkg::proto::north::XnorthOption;

class BApiHelper {
 public:
  void Init(BCommonConf* commonConf) { m_commonConf = commonConf; }

  int HandleBaseAPI(const XnorthOption& option, const std::string& url, const std::string& params, std::string& result);

  bool CheckUploadedFile(const std::string& commitedName, const std::string& targetName, const char* defaultName);

 private:
  int LoadCfgFileContent(const std::string& fileName, std::string& result);

  int SetCommandArg(const std::string& dirPath, const std::string& commandArgs);

  void GetDebugConfig(std::string& result);

 private:
  BCommonConf* m_commonConf;  //平台配置指针
};

}  // namespace xboard
}  // namespace xbrother