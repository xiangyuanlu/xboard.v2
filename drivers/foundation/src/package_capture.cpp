#include <absl/strings/str_format.h>
#include <fcntl.h>
#include <package_capture.h>
#include <sys/stat.h>
#include <unistd.h>

#include <ctime>
#include <nlohmann/json.hpp>

#include "log/log.h"
#include "pkg/util/os/dir.h"

char PackageCapture::HexASCII[16] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};

int PackageCapture::Start(const std::string& resId, const std::string& ip, int port, int time, const std::string& cmds,
                          int fileSize, const std::string& filePath, int onlyAbnormal, int recycleCapture, int mode) {
  resId_ = resId;
  ipAddr_ = ip;
  port_ = port;
  duration_ = time;
  commandList_ = cmds;
  fileSize_ = fileSize;
  onlyAbnormal_ = onlyAbnormal;
  recycleCapture_ = recycleCapture;
  mode_ = mode;

  if (mode_) {
    Stop();
    timeBegin_ = std::time(nullptr);
    udpFd_ = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK, 0);
    return 0;
  }

  if (filePath.empty()) return -1;

  InitFilePartitionNum();
  // 抓包按日期保存
  char* capTmp = new char[PATH_MAX];
  memset(capTmp, 0, PATH_MAX);
  struct StackGuard {
    char* stackPtr;
    StackGuard(char* ptr) : stackPtr(ptr) {}
    ~StackGuard() { delete[] stackPtr; }
  };
  StackGuard pathGuard(capTmp);
  auto timeT = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
  auto lt = *std::localtime(&timeT);
  std::string tmpDir = filePath + "/" + absl::StrFormat("%04d%02d%02d", lt.tm_year, lt.tm_mon + 1, lt.tm_mday);
  realpath(tmpDir.c_str(), capTmp);

  if (fileFd_ == -1) {
    if (access(capTmp, F_OK) == 0) {
      remove(capTmp);
    }
  }

  //如果抓包目录不存在则创建
  if (access(capTmp, F_OK) != 0) {
    if (createDir(capTmp, 0755) != 0) {
      Error("createDir {} failed", capTmp);
      return -1;
    }
  }

  int flags = O_LARGEFILE | O_NOATIME | O_RDWR | O_CREAT | O_APPEND;
  mode_t modes = S_IRUSR | S_IWUSR;

  // 本机存储且循环采集时，需要获取分片
  std::string filePathPartiton = MakePartition(std::string(capTmp));
  memset(capTmp, 0, PATH_MAX);
  realpath(filePathPartiton.c_str(), capTmp);
  fileFd_ = open(capTmp, flags, modes);
  if (fileFd_ < 0) {
    Stop();
    // Errorf("packet capture open file failed. path:%s", filePath.c_str());
    return -1;
  }
  return 0;
}
int PackageCapture::Stop() {
  if (udpFd_ >= 0) {
    close(udpFd_);
    udpFd_ = -1;
  }
  if (fileFd_ >= 0) {
    close(fileFd_);
    fileFd_ = -1;
  }
  return 0;
}

int PackageCapture::Capture(Command& cmd) {
  if (udpFd_ < 0 && fileFd_ < 0) return -1;
  if (cmd.inTrace == false) return -2;

  int timeNow = std::time(nullptr);

  if (duration_ > 0) {
    if ((timeNow < timeBegin_) || (timeNow - timeBegin_) > duration_ * 3600) {
      if (!recycleCapture_) {
        Stop();
        cmd.inTrace = false;
        return -3;
      }
    }
  }
  struct stat statbuf;
  if (fileSize_ > 0) {
    if (fstat(fileFd_, &statbuf) >= 0 && (statbuf.st_size / (1024 * 1024) >= fileSize_)) {
      if (!recycleCapture_ || (ftruncate(fileFd_, 0) < 0)) {
        Stop();
        cmd.inTrace = false;
        return -3;
      }
    }
  } else if (fileSize_ < 0) {
    Error("fileSize <= 0");
    return -3;
  }
  int cmdSts = cmd.cmdSts_ & 0xff;

  auto timeT = std::chrono::system_clock::to_time_t(cmd.execTime_);

  auto lt = *std::localtime(&timeT);

  auto milli = std::chrono::duration_cast<std::chrono::milliseconds>(cmd.execTime_.time_since_epoch()) % 1000;

  std::string logTrace = absl::StrFormat("%02d-%02d %02d:%02d:%02d.%03d command:%d,status:%d", lt.tm_mon + 1, lt.tm_mday, lt.tm_hour, lt.tm_min, lt.tm_sec,
                                         milli.count(), cmd.id_, cmdSts);

  if (cmdSts == CommandStatus::kStatusSendFail) {
    logTrace += ",send error\r\n";
  } else if (cmdSts == CommandStatus::kStatusNoResponse) {
    FormatSend(cmd, logTrace);
    logTrace += "\r\n";
  } else if (cmdSts == CommandStatus::kStatusResponseErr) {
    FormatSend(cmd, logTrace);
    FormatReceive(cmd, logTrace);
    logTrace += "\r\n";
  } else if (cmdSts == CommandStatus::kStatusOK) {
    if (!onlyAbnormal_) {
      FormatSend(cmd, logTrace);
      FormatReceive(cmd, logTrace);
      logTrace += "\r\n";
    }
  } else {
    logTrace += "\r\n";
  }
  if (udpFd_ < 0 && fileFd_ > 0) {
    return WriteFile(logTrace);
  }

  Send((uint8_t*)logTrace.data(), logTrace.size());
  return 0;
}

std::string PackageCapture::Status() {
  nlohmann::json jsData;
  if (mode_) {
    jsData["commands"] = commandList_;
    jsData["duration"] = duration_;
    jsData["ip"] = ipAddr_;
    jsData["port"] = port_;
    jsData["resource_id"] = resId_;
    jsData["status"] = udpFd_ >= 0 ? 1 : 0;
  } else {
    jsData["command_id"] = commandList_;
    jsData["file_size"] = fileSize_;
    jsData["resource_id"] = resId_;
    jsData["status"] = fileFd_ >= 0 ? 1 : 0;
  }
  jsData["only_abnormal"] = onlyAbnormal_;
  jsData["recycle_capture"] = recycleCapture_;
  jsData["mode"] = mode_;

  nlohmann::json js;

  js["error_code"] = "00";
  js["error_msg"] = "success";

  js["data"] = jsData;
  return js.dump();
}

int PackageCapture::Send(uint8_t* buffer, int len) {
  struct sockaddr_in destAddr;
  socklen_t socklen;

  destAddr.sin_family = AF_INET;
  destAddr.sin_addr.s_addr = inet_addr(ipAddr_.c_str());
  destAddr.sin_port = htons(port_);

  socklen = sizeof(destAddr);

  return sendto(udpFd_, buffer, len, MSG_NOSIGNAL, (struct sockaddr*)&destAddr, socklen);
}

int PackageCapture::WriteFile(const std::string& log) { return write(fileFd_, log.c_str(), log.size()); }

void PackageCapture::FormatSend(Command& cmd, std::string& logTrace) {
  auto timeT = std::chrono::system_clock::to_time_t(cmd.request_->timestamp);
  auto lt = *std::localtime(&timeT);
  auto milli = std::chrono::duration_cast<std::chrono::milliseconds>(cmd.request_->timestamp.time_since_epoch()) % 1000;

  int size = cmd.request_->buf.size();
  logTrace += "\r\n";
  logTrace += absl::StrFormat("%02d-%02d %02d:%02d:%02d.%03d send[%04d]:", lt.tm_mon + 1, lt.tm_mday, lt.tm_hour, lt.tm_min, lt.tm_sec, milli.count(), size);
  for (int i = 0; i < size; i++) {
    int hi = cmd.request_->buf[i] >> 4;

    logTrace += HexASCII[hi];

    int lo = uint32_t(cmd.request_->buf[i]) & 0x0f;
    logTrace += HexASCII[lo];
    logTrace += ' ';
  }
}

void PackageCapture::FormatReceive(Command& cmd, std::string& logTrace) {
  auto timeT = std::chrono::system_clock::to_time_t(cmd.response_->timestamp);
  auto lt = *std::localtime(&timeT);
  auto milli = std::chrono::duration_cast<std::chrono::milliseconds>(cmd.response_->timestamp.time_since_epoch()) % 1000;

  int size = cmd.response_->buf.size();
  logTrace += "\r\n";
  logTrace += absl::StrFormat("%02d-%02d %02d:%02d:%02d.%03d recv[%04d]:", lt.tm_mon + 1, lt.tm_mday, lt.tm_hour, lt.tm_min, lt.tm_sec, milli.count(), size);
  for (int i = 0; i < size; i++) {
    int hi = cmd.response_->buf[i] >> 4;

    logTrace += HexASCII[hi];

    int lo = uint32_t(cmd.response_->buf[i]) & 0x0f;
    logTrace += HexASCII[lo];
    logTrace += ' ';
  }
}

void PackageCapture::InitFilePartitionNum() {
  if (!filePartiton_.size()) {
    std::istringstream is;
    for (int i = 0; i < partitionNum_; ++i) {
      is.str(std::to_string(i));
      is >> std::setw(8) >> filePartiton_[i];
    }
  }
}

std::string PackageCapture::MakePartition(const std::string& filePath) {
  struct stat statbuf;
  if (fileSize_ > 0 && fileFd_ > 0) {
    if (fstat(fileFd_, &statbuf) >= 0 && (statbuf.st_size / (1024 * 1024) >= fileSize_)) {
      if (recycleCapture_) {
        index_ = (++index_) % partitionNum_;
      }
    }
  }
  return filePath + "/" + filePartiton_[index_];
}