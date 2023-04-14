#pragma once
#include <memory>
#include <string>
#include <vector>

#include "fineftp/server.h"

namespace xbrother {
namespace xboard {
struct FTPUserInfo {
  std::string userName;
  std::string userPwd;
  int permission;
};

struct FTPConfig {
  std::string path;
  std::string ip;
  std::string port;
  int thdNum;
  FTPUserInfo scUser;
  std::vector<FTPUserInfo> defaultUsers;
};

class BFtpService {
 public:
  BFtpService();
  ~BFtpService();

  int Init();
  int SetPath(const std::string &path);
  int AddUser(const std::string &userName, const std::string &pwd, int permission = Permission::All);
  int StartServer(int thrdNum = 1);
  int StopServer();
  int Restart();
  int GetFTPInfo(FTPConfig &ftpInfo);        //获取ftp信息
  int SetFTPInfo(const FTPConfig &ftpInfo);  //设置ftp信息

 private:
  int LoadConfig();
  int DefaultConfig();

 private:
  std::string m_localPath;
  std::shared_ptr<fineftp::FtpServer> m_ftpServer{nullptr};  // ftp服务器
  FTPConfig m_ftpCfg;
  const std::string m_cfgPath = "/home/xbrother/bnorth_config/ftp_config.json";
};

}  // namespace xboard
}  // namespace xbrother