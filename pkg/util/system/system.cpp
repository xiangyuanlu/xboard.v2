#include "system.h"

#include <arpa/inet.h>
#include <sys/sysinfo.h>
#include <sys/time.h>
#include <sys/vfs.h>
#include <unistd.h>

#include <chrono>
#include <ctime>
#include <fstream>
#include <future>
#include <iomanip>
#include <iostream>

#include "log/log.h"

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

int Reboot() {
  //异步延迟一分钟在重启
  auto future = std::async(std::launch::async, []() {
    std::this_thread::sleep_for(std::chrono::seconds(10));
    std::system("reboot");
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
    Error("set system time fail");
    return -1;
  }

  Info("set system time success");
  return 0;
}

float GetCpuUsageRatio() {
  // top -b -n 1 |grep idle |head -1 |awk -F "%" '{print $4}'
  CPUPacked cpuStat1;
  CPUPacked cpuStat2;
  float cpu;
  //第一次获取cpu使用情况
  GetCPUoccupy(cpuStat1);
  // usleep(1000 * 100);
  std::this_thread::sleep_for(std::chrono::milliseconds(100));
  //第二次获取cpu使用情况
  GetCPUoccupy(cpuStat2);
  //计算cpu使用率
  cpu = CalCPUoccupy(cpuStat1, cpuStat2);
  return cpu;

  // FILE *pipe = popen("top -b -n 1 |grep id |head -1 |awk -F \"%\" '{print $4}'", "r");
  // if (!pipe) {
  //   std::cout << "popen error" << std::endl;
  //   return 0;
  // }
  // char buf[128];
  // std::string ret;
  // while (!feof(pipe)) {
  //   if (fgets(buf, 128, pipe) != NULL) {
  //     ret += buf;
  //   }
  // }
  // pclose(pipe);
  // if (!ret.empty() && ret[ret.length() - 1] == '\n') {
  //   ret.erase(ret.length() - 1);
  // }
  // std::cout << "cpu:" << ret << "%" << std::endl;
}

void GetCPUoccupy(CPUPacked &cpust) {
  FILE *fd;
  int n;
  char buff[256];

  fd = fopen("/proc/stat", "r");
  fgets(buff, sizeof(buff), fd);
  sscanf(buff, "%s %lu %lu %lu %lu", cpust.name, &cpust.user, &cpust.nice, &cpust.system, &cpust.idle);
  fclose(fd);
}

float CalCPUoccupy(const CPUPacked &first, const CPUPacked &second) {
  /*unsigned long od, nd;
  unsigned long id, sd;
  float cpu_use = 0.f;
  od = (unsigned long)(first.user + first.nice + first.system + first.idle);  //第一次(用户+优先级+系统+空闲)
  nd = (unsigned long)(second.user + second.nice + second.system + second.idle);  //第二次（用户+优先级+系统+空闲）

  id = (unsigned long)(second.user - first.user);      //用户第一次和第二次的时间之差
  sd = (unsigned long)(second.system - first.system);  //系统第一次和第二次的时间之差
  if ((nd - od) != 0)
    cpu_use = ((sd + id) * 100.0) / (nd - od) * 1.0;  //((用户+系统)乘100)/(第一次和第二次的时间差)
  else
    cpu_use = 0;*/
  unsigned long fTotal = first.user + first.nice + first.system + first.idle;
  unsigned long sTotal = second.user + second.nice + second.system + second.idle;
  unsigned long fIdle = first.idle;
  unsigned long sIdle = second.idle;

  float cpu_use = 100.0 - ((fIdle + sIdle) * 1.0 / (fTotal + sTotal) * 100.0);
  return cpu_use;
}

float GetMemoryUsageRatio() {
  struct sysinfo sinfo;
  if (sysinfo(&sinfo) != 0) {
    Error("sysinfo error");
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
  unsigned long memTotal;
  unsigned long memFree;
  unsigned long memBuf;
  unsigned long memCached;
  unsigned long memActive;
  unsigned long memInactive;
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
  auto tm = *std::localtime(&tt);
  // auto date = path.substr(path.size() - std::string("YYYYMMDDHHmm.xxx").size());
  auto YY = atoi(date.substr(0, 4).c_str());
  auto MM = atoi(date.substr(4, 2).c_str());
  auto DD = atoi(date.substr(6, 2).c_str());

  return IsDateExpire(YY, MM, DD, expire);
}

}  // namespace util

}  // namespace xbrother
