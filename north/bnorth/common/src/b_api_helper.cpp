#include "b_api_helper.h"

#include <unistd.h>

#include "common_util.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

//字符串封装成xboard的success回包
void BApiHelper::AdvancedSuccess(std::string& body) {
  nlohmann::json jsonData = {{"error_code", "00"}, {"error_msg", "success"}, {"data", body}};
  body = jsonData.dump();
}

//封装成xboard的Error回包
void BApiHelper::AdvancedError(std::string& body) {
  std::string respHeader = "{\"error_code\":\"-1\",\"error_msg\":\"";
  body.insert(body.begin(), respHeader.begin(), respHeader.end());
  body += "\"}";
}

// json添加xboard的success信息
nlohmann::json BApiHelper::GetSuccessMsg() { return {{"error_code", "00"}, {"error_msg", "success"}}; }

/*B接口基础接口，不依赖服务是否启用
url各参数代表的功能:

export:导出文件路径(配置创建前可被调用)
import:导入文件路径(配置创建前可被调用)

linkSchema:连接信息样式
commandSchema:指令列表样式
columnSchema:客户端列表信息表头配置(配置创建前可被调用)

debugConfig:调试连接配置

getCommandArgs:获取指令参数,在指令列表和调试时使用
setCommandArgs:设置指令参数

*/
int BApiHelper::HandleBaseAPI(const XnorthOption& option, const std::string& url, const std::string& params,
                              std::string& result) {
  if (nullptr == m_commonConf) return CONFIG_ERROR;
  if (url == "export") {
    //导出文件，在schma中需要将params配置成文件名
    result = m_commonConf->BNorthHome + params;
    //文件是否存在已在API层判断
    return SUCCESS_X;
  } else if (url == "import") {
    //上传文件
    result = m_commonConf->BNorthHome + "temp/" + params;
    return SUCCESS_X;
  } else if (url == "linkSchema") {
    return LoadCfgFileContent(m_commonConf->fileConf.linkSchema, result);
  } else if (url == "commandSchema") {
    return LoadCfgFileContent(m_commonConf->fileConf.commandSchema, result);
  } else if (url == "columnSchema") {
    //列表页配置
    return LoadCfgFileContent(m_commonConf->fileConf.columnSchema, result);
  } else if (url == "debugConfig") {
    GetDebugConfig(result);
    return SUCCESS_X;
  } else if (url == "getCommandArgs") {
    if (option.id().empty()) return PARAMS_ERROR;
    //每个客户端可以保存不同的指令参数
    //如果该客户端还没有自定义的指令参数,使用公共默认参数
    auto fileName = params + ".args";
    if (LoadCfgFileContent(option.id() + "/" + fileName, result) != SUCCESS_X)
      return LoadCfgFileContent(m_commonConf->fileConf.defaultCmdArgs + fileName, result);
    return SUCCESS_X;
  } else if (url == "setCommandArgs") {
    //设置指令参数,直接将string写入文件
    if (option.id().empty()) return PARAMS_ERROR;
    auto dirPath = m_commonConf->BNorthHome + option.id();
    return SetCommandArg(dirPath, params);
  }
  return UNKNOW_ERROR;
}

//返回是否更新成功
bool BApiHelper::CheckUploadedFile(const std::string& commitedName, const std::string& targetName,
                                   const char* defaultName) {
  if (commitedName != targetName && commitedName != defaultName) {
    std::string filePath = m_commonConf->BNorthHome + "temp/" + targetName;
    if (access(filePath.c_str(), F_OK) != F_OK) return false;

    std::string cmd = "mv " + filePath + " " + m_commonConf->BNorthHome + targetName;
    if (0 == system(cmd.c_str())) return true;
    //执行失败，删除可能残存的文件
    Error("bnorth: executed command: {} failed", cmd);
    cmd = "rm " + filePath;
    Info("bnorth: executed clear temporary file command: {}", cmd);
    system(cmd.c_str());
  }
  return false;
}

int BApiHelper::LoadCfgFileContent(const std::string& fileName, std::string& result) {
  std::string filePath = m_commonConf->BNorthHome + fileName;
  return bnorth_util::ParseJsonFile(filePath, result) ? SUCCESS_X : NOT_EXIST_ERROR;
}

//设置报文指令参数(报文类型在commandArgs中)
int BApiHelper::SetCommandArg(const std::string& dirPath, const std::string& commandArgs) {
  //从body中查找Pk_Type,再将整个内容写入参数文件
  auto pos = commandArgs.find("PK_Type");
  if (pos == std::string::npos) return PARAMS_ERROR;
  pos = commandArgs.find('"', pos + 9);
  if (pos == std::string::npos) return PARAMS_ERROR;
  auto endPos = commandArgs.find('"', pos + 2);
  if (endPos == std::string::npos) return PARAMS_ERROR;
  auto pkType = commandArgs.substr(pos + 1, endPos - pos - 1);
  auto path = dirPath + "/" + pkType + ".args";
  if (!bnorth_util::SaveJsonFile(path, commandArgs)) return UNKNOW_ERROR;
  return SUCCESS_X;
}

void BApiHelper::GetDebugConfig(std::string& result) {
  nlohmann::json configJson;
  configJson["commandList"] = m_commonConf->webConf.commandList;
  configJson["debugInterval"] = m_commonConf->webConf.debugInterval;
  result = configJson.dump();
}

}  // namespace xboard
}  // namespace xbrother