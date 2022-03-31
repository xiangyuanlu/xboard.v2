#pragma once

#include <string>
#include <vector>

class CommandLog {
 public:
  CommandLog(Command& cmd, bool hex = true);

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
  Command& cmd_;
  bool hex_ = true;
  int id_;
  int errCode_;
  std::vector<std::string> logPacket_;
  std::vector<std::vector<std::string>> logSpot_;
};