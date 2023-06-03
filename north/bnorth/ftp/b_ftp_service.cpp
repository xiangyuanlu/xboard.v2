#include "b_ftp_service.h"

#include <fstream>
#include <iomanip>
#include <iostream>
#include <nlohmann/json.hpp>

#include "pkg/error/error_code.h"
#include "pkg/util/file/file.h"
#include "pkg/util/log/log.h"

// namespace xbrother {
// namespace xboard {
BFtpService::BFtpService() {}
BFtpService::~BFtpService() {}

int BFtpService::Init(const std::string &cfgPath) {
  m_cfgPath = cfgPath;
  if (LoadConfig() != SUCCESS_X) {
    Error("load ftp config error,use default config");
    DefaultConfig();
  }

  m_ftpServer = std::make_shared<fineftp::FtpServer>(atoi(m_ftpCfg.port.c_str()));
  SetLocalPath(m_ftpCfg.path);
  for (auto &user : m_ftpCfg.defaultUsers) {
    AddUser(user.userName, user.userPwd, user.permission);
  }
  AddUser(m_ftpCfg.scUser.userName, m_ftpCfg.scUser.userPwd, m_ftpCfg.scUser.permission);
  StartServer(m_ftpCfg.thdNum <= 0 ? 1 : m_ftpCfg.thdNum);

  return SUCCESS_X;
}

int BFtpService::LoadConfig() {
  if (!xbrother::util::FileExist(m_cfgPath)) {
    Error("ftp config not exst!");
    return NOT_EXIST_ERROR;
  }

  nlohmann::json jsFtpCfg;
  std::ifstream file(m_cfgPath);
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

    if (cfgJS.contains("scUser"))
      m_ftpCfg.scUser.userName = cfgJS["scUser"].get<std::string>();
    else
      return RULE_PARSE_ERROR;
    if (cfgJS.contains("scPwd"))
      m_ftpCfg.scUser.userPwd = cfgJS["scPwd"].get<std::string>();
    else
      return RULE_PARSE_ERROR;
    m_ftpCfg.scUser.permission = int(fineftp::Permission::All);  //默认最高权限

    if (cfgJS.contains("defaultUsers")) {
      auto usersJS = cfgJS["defaultUsers"];
      FTPUserInfo userInfo;
      for (auto &user : usersJS) {
        if (user.contains("name"))
          userInfo.userName = user["name"].get<std::string>();
        else
          continue;
        if (user.contains("pwd"))
          userInfo.userPwd = user["pwd"].get<std::string>();
        else
          continue;

        userInfo.permission = int(fineftp::Permission::All);  //默认最高权限
        m_ftpCfg.defaultUsers.push_back(userInfo);
      }
    }
  } catch (const std::exception &e) {
    Error("parse ftpconfig error:{}", e.what());
    return RULE_PARSE_ERROR;
  }

  return SUCCESS_X;
}

int BFtpService::DefaultConfig() {
  nlohmann::json jsFtpCfg;
  nlohmann::json jsServer;
  nlohmann::json jsDefaultUser;
  // jsDefaultUser = {{"name" : "Uploader", "pwd" : "123456"},
  //                  {"name" : "root", "pwd" : "123456"}};
  jsServer["ip"] = "127.0.0.1";
  jsServer["port"] = "6000";
  jsServer["path"] = "/";
  jsServer["thdNum"] = 4;
  jsServer["scUser"] = "sc";
  jsServer["scPwd"] = "sc123";
  jsServer["defaultUsers"] = jsDefaultUser;
  jsFtpCfg["ftpServer"] = jsServer;

  m_ftpCfg.path = "/";
  m_ftpCfg.ip = "127.0.0.1";
  m_ftpCfg.port = "6000";
  m_ftpCfg.thdNum = 4;
  m_ftpCfg.scUser.userName = "sc";
  m_ftpCfg.scUser.userPwd = "sc123";

  //生成一个默认json文件
  std::ofstream outfile(m_cfgPath.c_str());
  outfile << std::setw(4) << jsFtpCfg << std::endl;

  return SUCCESS_X;
}

int BFtpService::SetLocalPath(const std::string &path) {
  m_localPath = path;
  // m_ftpServer->addUserAnonymous(path, fineftp::Permission::All);
  return SUCCESS_X;
}

int BFtpService::AddUser(const std::string &userName, const std::string &pwd, int permission) {
  m_ftpServer->addUser(userName, pwd, m_localPath, fineftp::Permission::All);
  return SUCCESS_X;
}

int BFtpService::StartServer(int thrdNum) {
  bool ret = m_ftpServer->start(thrdNum);
  return SUCCESS_X;
}

int BFtpService::StopServer() {
  // m_ftpServer->stop();
  // system("killall ftpserver");
  return SUCCESS_X;
}

int main(int argc, char *argv[]) {
  std::string strPath;
  if (argc > 1) {
    strPath = argv[1];
    std::cout << "cfgPath:" << strPath << std::endl;
  } else {
#if defined(__x86_64)
    strPath = "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/norths/CTCBNorth/ftp_config.json";
#else
    strPath = "/xbrother/app/xtemplate/norths/CTCBNorth/ftp_config.json";
#endif
  }
  BFtpService server;
  server.Init(strPath);
  for (;;) {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  return SUCCESS_X;
}

// }  // namespace xboard
// }  // namespace xbrother