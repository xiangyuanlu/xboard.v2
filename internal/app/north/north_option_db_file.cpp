#include "internal/app/north/north_option_db_file.h"

#include <iostream>

#include "configs/config_json.h"
#include "internal/pkg/config/fileconf.h"
#include "internal/pkg/env/env.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

NorthOptionDBFile::NorthOptionDBFile() {}

NorthOptionDBFile::~NorthOptionDBFile() {}

int NorthOptionDBFile::Init(const std::string &conf) {
  //拿到配置
  std::shared_ptr<FileConf> cfg;
  xbrother::EnvVar::GetInstance()->CombineConf<FileConf>(conf, file_json, cfg);
  //读取配置文件
  std::ifstream file(cfg->path);
  if (file.is_open()) {
    try {
      file >> m_jsondata;
      if (m_jsondata.is_discarded()) {
        Error("file parse to json failed, path:{}", cfg->path);
        return FILE_PARSE_ERROR;
      }
    } catch (const std::exception &e) {
      Error("file parse failed, exception:{}, path:{}", e.what(), cfg->path);
      return FILE_PARSE_ERROR;
    }
  } else {
    Error("file open failed, path:{}", cfg->path);
    return FILE_OPEN_ERROR;
  }

  return SUCCESS_X;
}

int NorthOptionDBFile::GetAllOption(std::unordered_map<std::string, XnorthOption> &options) {
  try {
    XnorthOption natsOption;

    std::string target = m_jsondata.at("north_nats").at("target");
    std::string guid = m_jsondata.at("north_nats").at("guid");
    std::string id = m_jsondata.at("north_nats").at("id");
    std::string name = m_jsondata.at("north_nats").at("name");
    std::string protocol = m_jsondata.at("north_nats").at("protocol");
    std::string format = "json";
    if (m_jsondata.at("north_nats").contains("format")) {
      format = m_jsondata.at("north_nats").at("format");
    }

    natsOption.set_id(id);
    natsOption.set_name(name);
    natsOption.set_guid(guid);
    natsOption.set_target(target);
    natsOption.set_protocol(protocol);
    natsOption.set_option(format);  //兼容性不方便修改这个协议，用通用字段option表示format
    options[id] = natsOption;
  } catch (const std::exception &e) {
    Error("GetAllOption exception, info:{}", e.what());
    return FILE_GET_JSON_ERROR;
  }
  return SUCCESS_X;
}

int NorthOptionDBFile::UpdateOption(const std::string &id, const XnorthOption &option) {
  //暂不实现
  return SUCCESS_X;
}

int NorthOptionDBFile::DeleteOption(const std::string &id) {
  //暂不实现
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother
