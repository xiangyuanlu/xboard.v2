#pragma once

#include <cstdint>
#include <string>
#include <vector>

class ModbusTcpClient {
 public:
  ModbusTcpClient(std::string ip, int port, int slaveAddr, int timeoutMs = 3000);

  bool ReadHoldingRegisters(uint16_t regBegin, uint16_t regCount, std::vector<uint16_t>& values);

 private:
  bool Connect();
  void Disconnect();

  std::string ip_;
  int port_;
  int slaveAddr_;
  int timeoutMs_;
  int sockFd_ = -1;
};
