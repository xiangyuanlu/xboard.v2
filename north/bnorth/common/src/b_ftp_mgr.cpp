#include "b_ftp_mgr.h"

#include <fstream>
#include <iomanip>

#include "b_define.h"
#include "pkg/error/error_code.h"
#include "pkg/util/file/file.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {
BFtpServerMgr::BFtpServerMgr(const std::string &path) : m_cfgPath(path){};
BFtpServerMgr::~BFtpServerMgr() {}

int BFtpServerMgr::Clear() { StopServer(); }

int BFtpServerMgr::Init() {
  StopServer();
  if (LoadConfig() != SUCCESS_X) {
    Error("bnorth: load ftp config error,use default config");
    DefaultConfig();
  }

  xbrother::util::MakePath(m_ftpCfg.path);
  SetLocalPath(m_ftpCfg.path);
  // if (system("ps -C ftpserver") != 0) {
  std::string strCmd = m_ftpCfg.execPath + " " + m_cfgPath + " &";
  int ret = system(strCmd.c_str());
  if (ret == -1) {
    Error("bnorth: ftp start error:{}", strCmd);
    return PARAMS_ERROR;
  }

  Info("ftp start success");
  return SUCCESS_X;
}

int BFtpServerMgr::CreateDefaultPath(const std::string &SUID) {
  //创建默认路径
  auto stpRootPath = GetLocalPath();
  std::string ftpDataPath = stpRootPath + "/FACTORYCONFIG/DOWNLOAD/" + SUID + "/";
  if (!xbrother::util::MakePath(ftpDataPath)) {
    Error("bnorth: create factoryconfig error,path={}", ftpDataPath);
  }
  Info("bnorth: create factoryconfig success,path={}", ftpDataPath);

  ftpDataPath = stpRootPath + "/SCHEMECONFIG/DOWNLOAD/" + SUID + "/";
  if (!xbrother::util::MakePath(ftpDataPath)) {
    Error("bnorth: create schemeconfig error,path={}", ftpDataPath);
  }
  Info("bnorth: create schemeconfig success,path={}", ftpDataPath);
  return SUCCESS_X;
}

int BFtpServerMgr::LoadConfig() {
  if (!xbrother::util::FileExist(m_cfgPath)) {
    Error("bnorth: ftp config not exst!");
    return NOT_EXIST_ERROR;
  }

  nlohmann::json jsFtpCfg;
  std::ifstream file(m_cfgPath);
  if (!file.is_open()) {
    Error("bnorth: open ftpconfig not exit!");
    return RULE_PARSE_ERROR;
  }

  try {
    file >> jsFtpCfg;
    file.close();
    if (jsFtpCfg.is_discarded()) {
      Error("bnorth: parse json error");
      return RULE_PARSE_ERROR;
    }
    auto cfgJS = jsFtpCfg["ftpServer"];
    if (cfgJS.contains("execPath")) {
      m_ftpCfg.execPath = cfgJS["execPath"].get<std::string>();
    }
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
    // m_ftpCfg.scUser.permission = 511;  //默认最高权限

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

        // userInfo.permission = 511;  //默认最高权限
        m_ftpCfg.defaultUsers.push_back(userInfo);
      }
    }
  } catch (const std::exception &e) {
    Error("bnorth: parse ftpconfig error:{}", e.what());
    return RULE_PARSE_ERROR;
  }

  return SUCCESS_X;
}

bool BFtpServerMgr::GetOption(nlohmann::json &result) {
  bool updateFlag = false;
  auto portIt = result.find("FTP_port");
  auto userIt = result.find("FTP_user");
  auto passwordIt = result.find("FTP_password");
  if (portIt == result.end() || userIt == result.end() || passwordIt == result.end() ||
      (*portIt).get<std::string>() != m_ftpCfg.port || (*userIt).get<std::string>() != m_ftpCfg.scUser.userName ||
      (*passwordIt).get<std::string>() != m_ftpCfg.scUser.userPwd) {
    result["FTP_port"] = m_ftpCfg.port;
    result["FTP_user"] = m_ftpCfg.scUser.userName;
    result["FTP_password"] = m_ftpCfg.scUser.userPwd;
    updateFlag = true;
  }

  return updateFlag;
}

bool BFtpServerMgr::SetOption(nlohmann::json &result) {
  bool updateFlag = false;
  if (m_ftpCfg.port != result["FTP_port"].get<std::string>()) {
    m_ftpCfg.port = result["FTP_port"].get<std::string>();
    updateFlag = true;
  }
  if (m_ftpCfg.scUser.userName != result["FTP_user"].get<std::string>()) {
    m_ftpCfg.scUser.userName = result["FTP_user"].get<std::string>();
    updateFlag = true;
  }
  if (m_ftpCfg.scUser.userPwd != result["FTP_password"].get<std::string>()) {
    m_ftpCfg.scUser.userPwd = result["FTP_password"].get<std::string>();
    updateFlag = true;
  }
  if (updateFlag) {
    SetFTPInfo(m_ftpCfg);
  }
  return updateFlag;
}

int BFtpServerMgr::DefaultConfig() {
  nlohmann::json jsFtpCfg;
  nlohmann::json jsServer;
  nlohmann::json jsDefaultUser;
  jsServer["execPath"] = "/xbrother/app/xboard.v2/bin/ftpserver";
  jsServer["ip"] = "127.0.0.1";
  jsServer["port"] = "2121";
  jsServer["path"] = "/home/xbrother/SCFTP/";
  jsServer["thdNum"] = 4;
  jsServer["scUser"] = "sc";
  jsServer["scPwd"] = "sc123";
  jsServer["defaultUsers"] = jsDefaultUser;
  jsFtpCfg["ftpServer"] = jsServer;

  m_ftpCfg.path = "/home/xbrother/SCFTP/";
  m_ftpCfg.ip = "127.0.0.1";
  m_ftpCfg.port = "2121";
  m_ftpCfg.thdNum = 4;
  m_ftpCfg.scUser.userName = "sc";
  m_ftpCfg.scUser.userPwd = "sc123";

  //生成一个默认json文件
  std::ofstream outfile(m_cfgPath.c_str());
  outfile << std::setw(4) << jsFtpCfg << std::endl;
  outfile.close();

  return SUCCESS_X;
}

int BFtpServerMgr::SetLocalPath(const std::string &path) {
  m_localPath = path;
  // m_ftpServer->addUserAnonymous(path, fineftp::Permission::All);
  return SUCCESS_X;
}

std::string BFtpServerMgr::GetLocalPath() { return m_localPath; }

int BFtpServerMgr::AddUser(const std::string &userName, const std::string &pwd, int permission) {
  // m_ftpServer->addUser(userName, pwd, m_localPath, fineftp::Permission::All);
  return SUCCESS_X;
}

int BFtpServerMgr::StartServer(int thrdNum) {
  // bool ret = m_ftpServer->start(thrdNum);
  return SUCCESS_X;
}

int BFtpServerMgr::StopServer() {
  // m_ftpServer->stop();

  // 0 != system("kill -9 $(ps -ef |grep ftpserver |grep -v \"grep\"|head "
  //                                                          "-1|awk '{print $2}')")
  if (0 != system("killall -9 ftpserver") && 0 != system("pkill ftpserver")) {
    Error("bnorth: StopServer error");
  }
  return SUCCESS_X;
}

int BFtpServerMgr::GetFTPInfo(FTPConfig &ftpInfo) {
  ftpInfo = m_ftpCfg;
  return SUCCESS_X;
}

int BFtpServerMgr::SetFTPInfo(const FTPConfig &ftpInfo) {
  if (ftpInfo.scUser.userName.empty() || ftpInfo.scUser.userPwd.empty()) return PARAMS_ERROR;

  nlohmann::json jsFtpCfg;
  nlohmann::json jsServer;
  nlohmann::json jsDefaultUser = nlohmann::json::array();
  jsServer["execPath"] = ftpInfo.execPath;
  jsServer["ip"] = ftpInfo.ip;
  jsServer["port"] = ftpInfo.port;
  jsServer["path"] = ftpInfo.path;
  jsServer["thdNum"] = ftpInfo.thdNum;
  jsServer["scUser"] = ftpInfo.scUser.userName;
  jsServer["scPwd"] = ftpInfo.scUser.userPwd;
  if (!ftpInfo.defaultUsers.empty()) {
    for (auto &userInfo : ftpInfo.defaultUsers) {
      nlohmann::json userJs;
      userJs["name"] = userInfo.userName;
      userJs["pwd"] = userInfo.userPwd;
      jsDefaultUser.push_back(userJs);
    }
  }
  jsServer["defaultUsers"] = jsDefaultUser;
  jsFtpCfg["ftpServer"] = jsServer;

  std::ofstream outfile(m_cfgPath.c_str());
  outfile << std::setw(4) << jsFtpCfg << std::endl;
  outfile.close();

  //重启服务
  Restart();
  return SUCCESS_X;
}

int BFtpServerMgr::Restart() {
  StopServer();
  Init();
  Info("bnorth: restrat ftp success");
  return SUCCESS_X;
}

bool BFtpServerMgr::SynFTPPath2File(const std::string &filePath, const std::string &ftpPath) {
  if (filePath.empty() || ftpPath.empty()) {
    Error("bnorth: param is empty,filePath:{},ftpPath:{}", filePath, ftpPath);
    return false;
  }
  std::ifstream inFile(filePath);
  if (!inFile.is_open()) {
    Error("bnorth: open {} file error!", filePath);
    return false;
  }
  nlohmann::json jsFtpCfg;
  inFile >> jsFtpCfg;
  inFile.close();

  if (jsFtpCfg.contains("ftpServer") && jsFtpCfg["ftpServer"].contains("path")) {
    jsFtpCfg["ftpServer"]["path"] = ftpPath;
  } else {
    Error("bnorth: config file :{} error!", filePath);
    return false;
  }

  std::ofstream outFile(filePath);
  if (!outFile.is_open()) {
    Error("bnorth: open {} file error!", filePath);
    return false;
  }
  outFile << std::setw(4) << jsFtpCfg << std::endl;
  outFile.close();
  return true;
}

}  // namespace xboard
}  // namespace xbrother