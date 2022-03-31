#pragma once

#include <string>
#include <vector>

class CommandLog {
  friend class PingpongCommandExecutor;
  friend class SnmpPingpongCommandExecutor;
  friend class AssetsCommandExecutor;
  friend class UniverseCommandExecutor;
  friend class IIOCommandExecutor;

 public:
  CommandLog(Command& cmd);

  int CmdId() const;
  int ErrCode() const;

  std::string ErrMsg();

  std::vector<std::string>& PackageList();
  std::vector<std::vector<std::string>>& SpotList();

 private:
  int LogRequest(unsigned char* buffer, int size);
  int LogResponse(unsigned char* buffer, int size);

  int LogSpot(std::vector<std::string>& params);

 private:
  int id_;
  int errCode_;
  std::vector<std::string> logPacket_;
  std::vector<std::vector<std::string>> logSpot_;
};