#include "b_ftp_service.h"

#include <sys/stat.h>
#include <unistd.h>

#include <fstream>
#include <iomanip>
#include <iostream>
#include <nlohmann/json.hpp>

// #include "pkg/error/error_code.h"
// #include "pkg/util/file/file.h"
// #include "pkg/util/log/log.h"

// namespace xbrother {
// namespace xboard {
BFtpService::BFtpService() {}
BFtpService::~BFtpService() {}

int BFtpService::Init(const std::string &cfgPath) {
  m_cfgPath = cfgPath;
  if (LoadConfig() != 0) {
    // Error("load ftp config error,use default config");
    std::cout << "LoadConfig success" << std::endl;
    DefaultConfig();
  }

  std::cout << "LoadConfig success" << std::endl;
  m_ftpServer = std::make_shared<fineftp::FtpServer>(atoi(m_ftpCfg.port.c_str()));
  SetLocalPath(m_ftpCfg.path);
  for (auto &user : m_ftpCfg.defaultUsers) {
    AddUser(user.userName, user.userPwd, user.permission);
  }
  AddUser(m_ftpCfg.scUser.userName, m_ftpCfg.scUser.userPwd, m_ftpCfg.scUser.permission);
  StartServer(m_ftpCfg.thdNum <= 0 ? 1 : m_ftpCfg.thdNum);

  return 0;
}

int BFtpService::LoadConfig() {
  if (access(m_cfgPath.c_str(), F_OK) != F_OK) {
    // Error("ftp config not exst!");
    std::cout << "ftp config not exst!" << std::endl;
    return -1;
  }

  nlohmann::json jsFtpCfg;
  std::ifstream file(m_cfgPath);
  if (!file.is_open()) {
    // Error("open ftpconfig not exit!");
    std::cout << "open ftpconfig not exit!" << std::endl;
    return -1;
  }

  try {
    file >> jsFtpCfg;
    if (jsFtpCfg.is_discarded()) {
      // Error("parse json error");
      std::cout << "parse json error" << std::endl;
      return -1;
    }
    auto cfgJS = jsFtpCfg["ftpServer"];
    if (cfgJS.contains("ip"))
      m_ftpCfg.ip = cfgJS["ip"].get<std::string>();
    else
      return -1;

    if (cfgJS.contains("port"))
      m_ftpCfg.port = cfgJS["port"].get<std::string>();
    else
      return -1;

    if (cfgJS.contains("path"))
      m_ftpCfg.path = cfgJS["path"].get<std::string>();
    else
      return -1;

    if (cfgJS.contains("thdNum"))
      m_ftpCfg.thdNum = cfgJS["thdNum"].get<int>();
    else
      return -1;

    if (cfgJS.contains("scUser"))
      m_ftpCfg.scUser.userName = cfgJS["scUser"].get<std::string>();
    else
      return -1;
    if (cfgJS.contains("scPwd"))
      m_ftpCfg.scUser.userPwd = cfgJS["scPwd"].get<std::string>();
    else
      return -1;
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
    // Error("parse ftpconfig error:{}", e.what());
    std::cout << "parse ftpconfig error:" << e.what() << std::endl;
    return -1;
  }

  return 0;
}

int BFtpService::DefaultConfig() {
  nlohmann::json jsFtpCfg;
  nlohmann::json jsServer;
  nlohmann::json jsDefaultUser;
  // jsDefaultUser = {{"name" : "Uploader", "pwd" : "123456"},
  //                  {"name" : "root", "pwd" : "123456"}};
  jsServer["execPath"] = "/home/xbrother/projects/xboard.v2/dist/bin/ftpserver";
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

  return 0;
}

int BFtpService::SetLocalPath(const std::string &path) {
  m_localPath = path;
  // m_ftpServer->addUserAnonymous(path, fineftp::Permission::All);
  return 0;
}

int BFtpService::AddUser(const std::string &userName, const std::string &pwd, int permission) {
  m_ftpServer->addUser(userName, pwd, m_localPath, fineftp::Permission::All);
  return 0;
}

int BFtpService::StartServer(int thrdNum) {
  bool ret = m_ftpServer->start(thrdNum);
  return 0;
}

int BFtpService::StopServer() {
  // m_ftpServer->stop();
  // system("killall ftpserver");
  return 0;
}

int main(int argc, char *argv[]) {
  std::cout << "ftp main" << std::endl;
  std::string strPath;
  if (argc > 1) {
    strPath = argv[1];
    std::cout << "cfgPath:" << strPath << std::endl;
  } else {
#if defined(__x86_64)
    strPath = "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/norths/CTCBNorth/ftp_config.json";
    std::cout << "strPath:" << strPath << std::endl;
#else
    strPath = "/xbrother/app/xtemplate/norths/CTCBNorth/ftp_config.json";
#endif
  }
  std::cout << "strPath:" << strPath << std::endl;
  BFtpService server;
  server.Init(strPath);
  for (;;) {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  return 0;
}

// }  // namespace xboard
// }  // namespace xbrother