#include <absl/strings/str_format.h>
#include <dirent.h>
#include <fcntl.h>
#include <package_capture.h>
#include <pthread.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#include <chrono>
#include <ctime>
#include <nlohmann/json.hpp>
#include <thread>

#include "internal/pkg/config/collectconf.h"
#include "log/log.h"
#include "pkg/util/os/dir.h"

char PackageCapture::HexASCII[16] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};

PackageCapture::~PackageCapture() {
  if (rmExpiredFileThPtr_.get() != nullptr) {
    if (rmLoop_.load() && rmExpiredFileThPtr_->joinable()) {
      rmLoop_.store(false);
      rmExpiredFileThPtr_->join();
    }
  }
}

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
  filePath_ = filePath;

  if (mode_ == CaptureMode::CAPTURE_REMOTE_STORAGE) {
    Stop();
    timeBegin_ = std::time(nullptr);
    udpFd_ = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK, 0);
    return 0;
  }

  // 检查并初始化本地存储文件配置
  if (fileSize_ <= 0) {
    Error("fileSize <= 0");
    return -1;
  }

  if (filePath_.empty()) {
    Error("Capture file path is empty");
    return -1;
  }

  CheckAndRemoveDir();
  InitFilePartitionNum();
  int ret = CheckAndCreateCapDir();
  if (ret) {
    Stop();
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
  currentFile_ = "";
  return 0;
}

int PackageCapture::Capture(Command& cmd) {
  if (udpFd_ < 0 && fileFd_ < 0) return -1;
  if (cmd.inTrace == false) return -2;

  int timeNow = std::time(nullptr);

  if (duration_ > 0) {
    if ((timeNow < timeBegin_) || (timeNow - timeBegin_) > duration_ * 3600) {
      if (recycleCapture_ == CaptureRecycle::CAPTURE_NO_RECYCLE) {
        Stop();
        cmd.inTrace = false;
        return -3;
      }
    }
  }

  // 获取 YYYYYMMDD，检查抓包文件是否需要更新,需要更新则打开新文件
  int ret = CheckAndCreateCapDir();
  if (ret) {
    Stop();
    cmd.inTrace = false;
    return -3;
  }

  struct stat statbuf;
  if (fileSize_ > 0) {
    if (fstat(fileFd_, &statbuf) >= 0 && (statbuf.st_size / (1024 * 1024) >= fileSize_)) {
      if ((errno == ENOMEM) ||
          (((mode_ == CaptureMode::CAPTURE_LOCAL_STORAGE) && (recycleCapture_ == CaptureRecycle::CAPTURE_NO_RECYCLE)) ||
           (ftruncate(fileFd_, 0) < 0))) {
        Stop();
        cmd.inTrace = false;
        return -3;
      }
    }
  } else if (fileSize_ <= 0) {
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
    if (onlyAbnormal_ == CaptureAbnormal::CAPTURE_NORMAL) {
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
  if (mode_ == CaptureMode::CAPTURE_REMOTE_STORAGE) {
    jsData["commands"] = commandList_;
    jsData["duration"] = duration_;
    jsData["ip"] = ipAddr_;
    jsData["port"] = port_;
    jsData["resource_id"] = resId_;
    jsData["status"] = udpFd_ >= 0 ? 1 : 0;
  } else if (mode_ == CaptureMode::CAPTURE_LOCAL_STORAGE) {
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
      if (recycleCapture_ == CaptureRecycle::CAPTURE_RECYCLE) {
        index_ = (++index_) % (partitionNum_ - 1);
      }
    }
  }
  return filePath + "/" + filePartiton_[index_];
}

int PackageCapture::CheckAndCreateCapDir() {
  if (filePath_ == "") return 1;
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
  std::string tmpDir = filePath_ + "/" + absl::StrFormat("%04d%02d%02d", lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday);
  if (realpath(tmpDir.c_str(), capTmp) == nullptr) {
    Error("realpath {} failed", tmpDir.c_str());
    return 1;
  }

  if (fileFd_ == -1) {
    if (access(capTmp, F_OK) == 0) {
      remove(capTmp);
    }
  }

  //如果抓包目录不存在则创建
  if (access(capTmp, F_OK) != 0) {
    if (createDir(capTmp, 0755) != 0) {
      Error("createDir {} failed", capTmp);
      return 1;
    }
  }

  // 需要获取文件分片，循环采集时当前分片已满时，则换下一个文件存储
  std::string filePathPartiton = MakePartition(std::string(capTmp));
  if ((currentFile_ == filePathPartiton) && (fileFd_ > 0)) {
    // 文件已经打开
    return 0;
  }
  currentFile_ = filePathPartiton;

  int flags = O_LARGEFILE | O_NOATIME | O_RDWR | O_CREAT | O_APPEND;
  mode_t modes = S_IRUSR | S_IWUSR;

  memset(capTmp, 0, PATH_MAX);
  if (realpath(filePathPartiton.c_str(), capTmp) == nullptr) {
    Error("realpath failed. path:%s", filePathPartiton.c_str());
    return -1;
  }
  fileFd_ = open(capTmp, flags, modes);
  if (fileFd_ < 0) {
    Stop();
    Error("packet capture open file failed. path:%s", filePathPartiton.c_str());
    return -1;
  }
  // 获取的分片可能还保存着当天的旧数据，需要清空数据
  if (ftruncate(fileFd_, 0) < 0) {
    Stop();
    Error("fail to clear file data. path:%s", filePathPartiton.c_str());
    return -1;
  }
  return 0;
}

void PackageCapture::CheckAndRemoveDir() {
  if (filePath_.empty()) return;

  Info("open cap dir {}", filePath_);
  DIR* dir = opendir(filePath_.c_str());
  if (dir != nullptr) {
    Info("open cap dir success");
    struct dirent* entry;
    struct stat st;
    std::string tmpDir;
    std::string name;
    while ((entry = readdir(dir)) != nullptr) {
      name = entry->d_name;
      if (name == "." || name == "..") {
        continue;
      }

      Info("open cap sub file {}", entry->d_name);
      tmpDir = filePath_ + "/" + entry->d_name;
      if (stat(tmpDir.c_str(), &st) < 0) {
        Error("fail to get stat, file {}", entry->d_name);
        continue;
      }
      if (S_ISDIR(st.st_mode)) {
        Info("open cap sub dir {}", name);
        auto timeT = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
        auto lt = *std::localtime(&timeT);
        try {
          int dirTimeNow = std::stoi(absl::StrFormat("%04d%02d%02d", lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday));
          int dirTiime = std::stoi(name);
          Info("time {} to int {}",
               std::stoi(absl::StrFormat("%04d%02d%02d", lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday)), dirTimeNow);
          Info("time {} to int {}", name, dirTiime);
          if (dirTimeNow - dirTiime > 30) {
            // 抓包数据超过30天需要删除
            std::lock_guard<std::mutex> rmLock(rmCapDirMutex_);
            std::string expiredDir = filePath_ + "/" + name;
            auto it = std::find_if(toBeRmDir_.begin(), toBeRmDir_.end(),
                                   [&expiredDir](const std::string& path) { return path == expiredDir; });
            if (it == toBeRmDir_.end()) {
              toBeRmDir_.push_back(expiredDir);
            }
          }
        } catch (const std::exception& e) {
          Error("fail transform time to int, exception {}", e.what());
        }
      }
    }
  }
  // 开启一个短线程删除文件，避免阻塞业务
  // 如果删除线程已经启动则不用再开线程
  if (rmExpiredFileThPtr_.get() != nullptr) {
    return;
  }
  rmLoop_.store(true);

  rmExpiredFileThPtr_ = std::make_unique<std::thread>([&]() {
    try {
      pthread_setname_np(pthread_self(), "rm_ex_cap_th");
    } catch (const std::exception& e) {
      Error("fail to name the thread to delete expired cap dir, exception: {}", e.what());
    }
    while (rmLoop_.load()) {
      std::this_thread::sleep_for(std::chrono::seconds(3));
      std::lock_guard<std::mutex> rmLock(rmCapDirMutex_);
      while (!toBeRmDir_.empty()) {
        auto expiredDir = toBeRmDir_.front();
        if (rmdir(expiredDir.c_str()) == 0) {
          toBeRmDir_.pop_front();
        }
      }
    }
  });
  closedir(dir);
}