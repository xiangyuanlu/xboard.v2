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
  CommandLog(int id);

  int LogRequest(const char* buffer, int size);
  int LogResponse(const char* buffer, int size);

  int LogSpot(std::vector<std::string>& params);

  int CmdId() const;
  int ErrCode() const;

  std::string ErrMsg();

  std::vector<std::string>& PackageList();
  std::vector<std::vector<std::string>>& SpotList();

 private:
  int id_;
  int errCode_;
  std::vector<std::string> logPacket_;
  std::vector<std::vector<std::string>> logSpot_;
};