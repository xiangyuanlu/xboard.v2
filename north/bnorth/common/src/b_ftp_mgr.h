#pragma once
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <thread>
#include <vector>

namespace xbrother {
namespace xboard {
struct FTPUserInfo {
  std::string userName;
  std::string userPwd;
  int permission;
};

struct FTPConfig {
  std::string execPath;
  std::string path;
  std::string ip;
  std::string port;
  int thdNum;
  FTPUserInfo scUser;
  std::vector<FTPUserInfo> defaultUsers;
};

class BFtpServerMgr {
 public:
  BFtpServerMgr(const std::string &path);
  ~BFtpServerMgr();

  int Init();
  int SetLocalPath(const std::string &path);
  std::string GetLocalPath();

  int GetFTPInfo(FTPConfig &ftpInfo);        //获取ftp信息
  int SetFTPInfo(const FTPConfig &ftpInfo);  //设置ftp信息

  bool GetOption(nlohmann::json &result);  //获取ftp信息给xweb回显

  bool SetOption(nlohmann::json &result);  //获取ftp信息给xweb回显

  int Clear();

  bool SynFTPPath2File(const std::string &filePath, const std::string &ftpPath);

  int CreateDefaultPath(const std::string &SUID);

 private:
  int StartServer(int thrdNum = 1);
  int StopServer();
  int Restart();
  int LoadConfig();
  int DefaultConfig();
  int AddUser(const std::string &userName, const std::string &pwd, int permission);
  int Server();

 private:
  std::thread m_FTPThread;
  std::string m_localPath{};
  FTPConfig m_ftpCfg{};
  std::string m_cfgPath{};
};

}  // namespace xboard
}  // namespace xbrother