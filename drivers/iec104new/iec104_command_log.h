#pragma once

#include <string>
#include <vector>

class IEC104CommandLog {
 public:
  IEC104CommandLog();

  int CmdId() const;
  int ErrCode() const;

  std::string ErrMsg();

  int logRequest(uint8_t* buffer, int size);
  int logResponse(uint8_t* buffer, int size);
  int logSpot(std::vector<std::string>& params);
  std::vector<std::string>& packageList();
  std::vector<std::vector<std::string>>& spotList();

  static int count;

 private:
  bool hex_ = true;
  int commandId;
  std::vector<std::string> logPacket_;
  std::vector<std::vector<std::string>> logSpot_;
};