#pragma once

#include <string>
#include <vector>

class CommandLog {
 public:
  CommandLog(int id);

  int LogRequest(const char* buffer, int size);
  int LogResponse(const char* buffer, int size);

  int LogSpot(std::vector<std::string>& params);

  int CmdId() const;
  int ErrCode() const;

  std::string ErrMsg();

 private:
  int id_;
  int errCode_;
  std::vector<std::string> logPacket_;
  std::vector<std::vector<std::string>> logSpot_;
};