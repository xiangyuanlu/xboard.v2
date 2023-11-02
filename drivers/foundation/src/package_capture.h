
#pragma once
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include <string>

#include "command.h"
class PackageCapture {
 public:
  int Start(const std::string& resId, const std::string& ip, int port, int time, const std::string& cmds, int fileSize,
            const std::string& filePath, int onlyAbnormal, int recycleCapture, int mode);
  int Stop();

  int Capture(Command& cmd);

  std::string Status();

 private:
  int Send(uint8_t* buffer, int len);

  void FormatSend(Command& cmd, std::string& log);
  void FormatReceive(Command& cmd, std::string& log);
  int WriteFile(const std::string& log);
  std::string MakePartition(const std::string& filePath);
  void InitFilePartitionNum();

 private:
  static char HexASCII[16];
  std::string commandList_;
  int timeBegin_ = 0;
  int udpFd_ = -1;
  std::string resId_;
  std::string ipAddr_;
  int port_;
  int duration_;  //抓包持续时间，小时为单位
  int fileSize_ = 20;
  std::string filePath_ = "";
  int fileFd_ = -1;
  int onlyAbnormal_ = 0;
  int recycleCapture_ = 0;
  int mode_ = 0;
  // 循环抓包时需要多文件分片保存，需要数据结构：
  // 分片索引 index_
  // std::unordered_map<int, std::string>
  // key: 分片索引 ====> value: 分片路径
  int index_ = 0;
  std::unordered_map<int, std::string> filePartiton_;
  int partitionNum_ = 1024;
};