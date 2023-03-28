#include "b_ftp_service.h"

#include <nlohmann/json.hpp>

#include "pkg/error/error_code.h"

namespace xbrother {
namespace xboard {
BFtpService::BFtpService() {}
BFtpService::~BFtpService() {}

int BFtpService::Init() {
  if (!LoadConfig()) {
    Info("load ftp config error,use default config");
    LoadDefaultConfig();
  }

  m_ftpServer = make_shared<fineftp::FtpServer>(m_ftpCfg.port);
  SetPath(m_ftpCfg.path);
  for (auto &user : m_ftpCfg.vecUsers) {
    AddUser(user.userName, user.userPwd, user.permission);
  }
  StartServer(m_ftpCfg.thdNum);

  return SUCCESS_X;
}

int BFtpService::SetPath(const std::string &path) {
  m_localPath = path;
  m_ftpServer->addUserAnonymous(path, fineftp::Permission::All);
  return SUCCESS_X;
}

int BFtpService::AddUser(const std::string &userName, const std::string &pwd, int permission) {
  m_ftpServer->AddUser(userName, pwd, Permission::All);
  return SUCCESS_X;
}

int BFtpService::LoadConfig() {
  const std::string path = "/home/xbrother/bnorth_config/ftpconfig.json";

  if (!FileExist(path)) {
    Error("ftp config not exst!");
    return NOT_EXIST_ERROR;
  }

  nlohmann::json jsFtpCfg;
  std::ifstream file(path);
  if (!file.is_open()) {
    Error("open ftpconfig not exit!");
    return RULE_PARSE_ERROR;
  }

  try {
    file >> jsFtpCfg;
    if (jsFtpCfg.is_discarded()) {
      Error("parse json error");
      return RULE_PARSE_ERROR;
    }
    auto cfgJS = jsFtpCfg["ftpServer"];
    if (cfgJS.contains("ip"))
      m_ftpCfg.ip = cfgJS["ip"].get<std::string>();
    else
      return RULE_PARSE_ERROR;

    if (cfgJS.contains("port"))
      m_ftpCfg.port = cfgJS["port"].get<std::string>();
    else
      return RULE_PARSE_ERROR;

    if (cfgJS.contains("path"))
      m_ftpCfg.path = cfgJS["path"].get<std::string>();
    else
      return RULE_PARSE_ERROR;

    if (cfgJS.contains("thdNum"))
      m_ftpCfg.thdNum = cfgJS["thdNum"].get<int>();
    else
      return RULE_PARSE_ERROR;

    if (cfgJS.contains("users")) {
      auto usersJS = cfgJS["users"];
      FTPUserInfo userInfo;
      for (auto &user : usersJS) {
        if (user.contain("name"))
          userInfo.userName = user["name"].get<std::string>();
        else
          continue;
        if (user.contain("pwd"))
          userInfo.userPwd = user["pwd"].get<std::string>();
        else
          continue;
        if (user.contain("permission"))
          userInfo.permission = user["permission"].get<std::string>();
        else
          continue;
        m_ftpCfg.vecUsers.push_back(userInfo);
      }
    }
  } catch (const std::exception &e) {
    Error("parse ftpconfig error:{}", e.what());
    return RULE_PARSE_ERROR;
  }

  return SUCCESS_X;
}

int BFtpService::DefaultConfig() {
  m_ftpCfg.ip = "127.0.0.1";
  m_ftpCfg.path = "/";
  m_ftpCfg.port = "2121";
  m_ftpCfg.thdNum = 1;
  m_ftpCfg.vecUsers.clear();
  return SUCCESS_X;
}

int BFtpService::StartServer(int thrdNum) {
  m_ftpServer->start(thrdNum);
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother
