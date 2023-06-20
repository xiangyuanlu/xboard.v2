#pragma once
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "fineftp/server.h"

// namespace xbrother {
// namespace xboard {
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

  int Init(const std::string &cfgPath);
  int SetLocalPath(const std::string &path);

 private:
  int StartServer(int thrdNum = 1);
  int StopServer();
  int LoadConfig();
  int DefaultConfig();
  int AddUser(const std::string &userName, const std::string &pwd, int permission);

 private:
  std::shared_ptr<fineftp::FtpServer> m_ftpServer{nullptr};  // ftp服务器
  FTPConfig m_ftpCfg{};
  std::string m_cfgPath{};
  std::string m_localPath{};
};

// }  // namespace xboard
// }  // namespace xbrother