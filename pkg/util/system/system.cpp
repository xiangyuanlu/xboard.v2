#include "system.h"

#include <arpa/inet.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/sysinfo.h>
#include <sys/time.h>
#include <sys/vfs.h>
#include <unistd.h>

#include <chrono>
#include <cstring>
#include <ctime>
#include <fstream>
#include <future>
#include <iomanip>
#include <iostream>

namespace xbrother {
namespace util {

std::string GetAU02Version() {
#if defined(__x86_64)
  return "X86_64_DEBUG";
#else
  auto auVersion = getenv("AU_VERSION");
  return auVersion ? std::string(auVersion) : "NULL";
#endif
}

std::string GetHardwareModel() {
  if (access("/dev/fb0", F_OK) == F_OK) {
    return "XBM";
  } else if (access("/dev/i2c-1", F_OK) == F_OK && access("/dev/i2c-0", F_OK) != F_OK) {
    return "FSU-FSU01";
  } else if (access("/dev/i2c-5", F_OK) == F_OK) {
    return "RBC02-PRO";
  } else if (access("/dev/i2c-2", F_OK) == F_OK) {
    return "RBC02-PHX";
  } else if (access("/dev/i2c-2", F_OK) != F_OK && access("/dev/i2c-0", F_OK) == F_OK) {
    return "RBC02";
  }
  return "RBA02";
}

std::string GetTFCardPath() {
  std::string mountPath;
#if defined(__x86_64)
  std::ifstream mountsFile("/home/xbrother/tmpData/Spot/tmpmounts");
#else
  std::ifstream mountsFile("/proc/mounts");
#endif
  if (!mountsFile.is_open()) return mountPath;
  std::string strLine;
  while (std::getline(mountsFile, strLine)) {
    auto pos = strLine.find("/media/mmcblk");
    if (pos != std::string::npos) {
      auto endPos = strLine.find(' ', pos);
      mountPath = strLine.substr(pos, endPos - pos);
      if (mountPath.find("/media/") != std::string::npos) {
        return mountPath;
      }
    }
  }
  return mountPath;
}

//获取网口MAC地址
std::string GetMAC(const std::string &iface) {
  int sock = socket(AF_INET, SOCK_DGRAM, 0);
  if (sock == -1) {
    perror("socket");
    return "";
  }

  struct ifreq ifr;
  std::strncpy(ifr.ifr_name, iface.c_str(), sizeof(ifr.ifr_name));  // NOSONAR
  ifr.ifr_name[sizeof(ifr.ifr_name) - 1] = '\0';  //手动添加终止符
  if (ioctl(sock, SIOCGIFHWADDR, &ifr) == -1) {
    perror("ioctl");
    close(sock);
    return "";
  }

  close(sock);

  unsigned char *mac = reinterpret_cast<unsigned char *>(ifr.ifr_hwaddr.sa_data);

  std::stringstream ss;
  ss << std::hex << std::uppercase << std::setfill('0');
  for (int i = 0; i < 6; i++) {
    ss << std::setw(2) << static_cast<int>(mac[i]);
    if (i < 5) ss << ':';
  }
  return ss.str();
}

int Reboot() {
  //异步延迟一分钟在重启
  auto future = std::async(std::launch::async, []() {
    std::this_thread::sleep_for(std::chrono::seconds(10));
    putenv("LD_LIBRARY_PATH=/lib");
    std::system("reboot");
    putenv("LD_LIBRARY_PATH=/xbrother/app/lib:/xbrother/app/usr/lib");
  });

  future.wait();
  return 0;
}

int SynClock(const DateTime &inTime) {
  struct timeval timeTV;
  struct tm *pTm;
  time_t timeP;

  time(&timeP);

  pTm = localtime(&timeP);
  pTm->tm_year = inTime.year - 1900;
  pTm->tm_mon = inTime.month - 1;
  pTm->tm_mday = inTime.day;
  pTm->tm_hour = inTime.hour;
  pTm->tm_min = inTime.minute;
  pTm->tm_sec = inTime.second;

  timeP = mktime(pTm);
  timeTV.tv_sec = timeP;
  timeTV.tv_usec = 0;

  // 需要root权限
  if (settimeofday(&timeTV, NULL) == -1) {
    return -1;
  }

  return 0;
}

float GetCpuUsageRatio() {
  long long idleTime1, totalTime1;
  GetCpuUsed(idleTime1, totalTime1);

  std::this_thread::sleep_for(std::chrono::milliseconds(500));

  long long idleTime2, totalTime2;
  GetCpuUsed(idleTime2, totalTime2);

  // 计算CPU使用率
  return 100.0 - (static_cast<float>(idleTime2 - idleTime1) / static_cast<float>(totalTime2 - totalTime1) * 100.0);
}

float GetMemoryUsageRatio() {
  struct sysinfo sinfo;
  if (sysinfo(&sinfo) != 0) {
    return 0;
  }
  //总内存 MB
  int total = sinfo.totalram / 1024 / 1024;
  //空闲内存 MB
  int free = sinfo.freeram / 1024 / 1024;
  //已使用 MB
  int use = total - free;
  float useRatio = ((use * 100.0) / total * 1.0);
  return useRatio;
}

float GetMemoryUsageRatio1() {
  //兼任arm系统，没有MemAvailable字段，用free+buffer+cached表示
  float useRatio = 0.f;
  std::ifstream memInfo("/proc/meminfo");
  std::string line;
  unsigned long memTotal = 0;
  unsigned long memFree = 0;
  unsigned long memBuf = 0;
  unsigned long memCached = 0;
  unsigned long memActive = 0;
  unsigned long memInactive = 0;
  while (std::getline(memInfo, line)) {
    if (line.find("Swap") != std::string::npos) continue;
    if (line.find("MemTotal:") != std::string::npos) {
      memTotal = std::atol(line.substr(line.find(":") + 1).c_str());
    } else if (line.find("MemFree:") != std::string::npos) {
      memFree = std::atol(line.substr(line.find(":") + 1).c_str());
    } else if (line.find("Buffers:") != std::string::npos) {
      memBuf = std::atol(line.substr(line.find(":") + 1).c_str());
    } else if (line.find("Cached:") != std::string::npos) {
      memCached = std::atol(line.substr(line.find(":") + 1).c_str());
    } else if (line.find("Active:") != std::string::npos) {
      memActive = std::atol(line.substr(line.find(":") + 1).c_str());
    } else if (line.find("Inactive:") != std::string::npos) {
      memInactive = std::atol(line.substr(line.find(":") + 1).c_str());
    }
  }
  unsigned long memUse = memTotal - memFree;
  if (memBuf > 0 || memCached > 0) {
    memUse -= (memBuf + memCached);
  } else {
    memUse -= (memActive + memInactive);
  }

  // std::cout << "memTotal:" << memTotal << std::endl;
  // std::cout << "memFree:" << memFree << std::endl;
  // std::cout << "memBuf:" << memBuf << std::endl;
  // std::cout << "memCached:" << memCached << std::endl;
  useRatio = memUse * 100.0 / memTotal;
  // std::cout << "useRatio1:" << useRatio << std::endl;
  return useRatio;
}

float GetDiskUsageRatio() {
  struct statfs sfs;
  float disk_have = 0.f;
  statfs("/", &sfs);
  disk_have = (sfs.f_blocks - sfs.f_bfree) * 100 * 1.0 / (sfs.f_blocks - sfs.f_bfree + sfs.f_bavail) * 1.0 + 1;
  return disk_have;
}

//格式:YYYY-MM-DD hh:mm:ss
std::string GetLocalTime() {
  auto now = std::chrono::system_clock::now();
  auto tt = std::chrono::system_clock::to_time_t(now);
  auto tm = *std::localtime(&tt);
  char buf[32] = {0};
  std::strftime(buf, 32, "%Y-%m-%d %H:%M:%S", &tm);
  return std::string(buf);
}

std::string GetLocalTime(time_t t) {
  if (t <= 0) return "0";
  auto tm = *std::localtime(&t);
  char buf[32] = {0};
  std::strftime(buf, 32, "%Y-%m-%d %H:%M:%S", &tm);
  return std::string(buf);
}

std::string GetDateFileName() {
  auto now = std::chrono::system_clock::now();
  auto tt = std::chrono::system_clock::to_time_t(now);
  auto tm = *std::localtime(&tt);
  std::stringstream ss;
  ss << std::setw(4) << std::setfill('0') << tm.tm_year + 1900;
  ss << std::setw(2) << std::setfill('0') << tm.tm_mon + 1;
  ss << std::setw(2) << std::setfill('0') << tm.tm_mday;
  ss << std::setw(2) << std::setfill('0') << tm.tm_hour;
  ss << std::setw(2) << std::setfill('0') << tm.tm_min;
  return ss.str();
}

bool IsNewDay(const std::string &date) {
  if (date.empty() || date.size() < sizeof("yyyymmdd") - 1) return false;
  auto now = std::chrono::system_clock::now();
  auto tt = std::chrono::system_clock::to_time_t(now);
  auto tm = *std::localtime(&tt);
  // auto date = path.substr(path.size() - std::string("YYYYMMDDHHmm.xxx").size());
  auto YY = atoi(date.substr(0, 4).c_str());
  auto MM = atoi(date.substr(4, 2).c_str());
  auto DD = atoi(date.substr(6, 2).c_str());

  if (YY == tm.tm_year + 1900 && MM == tm.tm_mon + 1 && DD == tm.tm_mday) {
    return false;
  }
  return true;
}

int GetDaysInMonth(int year, int month) {
  int days = 30;
  if (month == 2) {
    if ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0) {
      days = 29;
    } else {
      days = 28;
    }
  } else if (month == 4 || month == 6 || month == 9 || month == 11) {
    days = 30;
  } else {
    days = 31;
  }
  return days;
}

void GetCpuUsed(long long &idleTime, long long &totalTime) {
  std::ifstream statFile("/proc/stat");
  std::string line;

  // 读取第一行，该行包含总的CPU统计信息
  std::getline(statFile, line);

  // 提取各个CPU统计数据
  std::istringstream iss(line);
  std::string cpuLabel;
  long long user, nice, system, idle, iowait, irq, softirq, steal, guest, guestNice;

  iss >> cpuLabel >> user >> nice >> system >> idle >> iowait >> irq >> softirq >> steal >> guest >> guestNice;

  // 计算总的CPU使用时间
  idleTime = idle + iowait;
  totalTime = user + nice + system + idleTime + irq + softirq + steal + guest + guestNice;
}

bool IsDateExpire(int year, int month, int day, int expire) {
  std::chrono::system_clock::time_point now = std::chrono::system_clock::now();
  std::time_t nowTime = std::chrono::system_clock::to_time_t(now);
  std::tm *nowTM = std::localtime(&nowTime);
  std::tm targetDateTM = {0};
  targetDateTM.tm_year = year - 1900;
  targetDateTM.tm_mon = month - 1;
  targetDateTM.tm_mday = day;
  std::time_t nowDate = std::mktime(nowTM);
  std::time_t targetDate = std::mktime(&targetDateTM);

  auto secondsPerDay = 60 * 60 * 24;
  auto daysDiff = std::difftime(nowDate, targetDate) / secondsPerDay;
  return daysDiff > expire;
}

bool IsDateExpire(const std::string &date, int expire) {
  if (date.empty() || date.size() < sizeof("yyyymmdd") - 1) return false;
  auto now = std::chrono::system_clock::now();
  auto tt = std::chrono::system_clock::to_time_t(now);
  // auto tm = *std::localtime(&tt);
  // auto date = path.substr(path.size() - std::string("YYYYMMDDHHmm.xxx").size());
  auto YY = atoi(date.substr(0, 4).c_str());
  auto MM = atoi(date.substr(4, 2).c_str());
  auto DD = atoi(date.substr(6, 2).c_str());

  return IsDateExpire(YY, MM, DD, expire);
}

time_t String2Timestamp(const std::string &timeStr) {
  std::tm tm{};
  std::istringstream ss(timeStr);
  ss >> std::get_time(&tm, "%Y-%m-%d %H:%M:%S");
  if (ss.fail()) return -1;
  return std::mktime(&tm);
}

}  // namespace util

}  // namespace xbrother
