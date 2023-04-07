#include "b_common.h"

#include <sys/sysinfo.h>
#include <sys/time.h>
#include <sys/vfs.h>
#include <unistd.h>

#include <chrono>
#include <ctime>
#include <fstream>
#include <nlohmann/json.hpp>
#include <string>

#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {
BCommon::BCommon() {}
BCommon::~BCommon() {}
int BCommon::GetSysteamInfo(FSURunInfo &fsuInfo) {
  //获取cpu占用率
  fsuInfo.cpu = GetCpuUsageRatio();
  //获取内存使用率
  fsuInfo.mem = GetMemoryUsageRatio();
  //获取磁盘占用率
  fsuInfo.disk = GetDiskUsageRatio();
  //获取本地时间
  fsuInfo.localtime = GetLocalTime();
  return SUCCESS_X;
}

int BCommon::Reboot() {
  std::string stdCmd = "reboot";
  system(stdCmd.c_str());
  return SUCCESS_X;
}

int BCommon::SynClock(const DateTime &inTime) {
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
  return SUCCESS_X;
}

float BCommon::GetCpuUsageRatio() {
  CPUPacked cpuStat1;
  CPUPacked cpuStat2;
  int cpu;
  //第一次获取cpu使用情况
  GetCPUoccupy(cpuStat1);
  usleep(1000);
  //第二次获取cpu使用情况
  GetCPUoccupy(cpuStat2);
  //计算cpu使用率
  cpu = CalCPUoccupy(cpuStat1, cpuStat2);
  return cpu;
}

void BCommon::GetCPUoccupy(CPUPacked &cpust) {
  FILE *fd;
  int n;
  char buff[256];

  fd = fopen("/proc/stat", "r");
  fgets(buff, sizeof(buff), fd);
  sscanf(buff, "%s %u %u %u %u", cpust.name, &cpust.user, &cpust.nice, &cpust.system, &cpust.idle);
  fclose(fd);
}

float BCommon::CalCPUoccupy(const CPUPacked &first, const CPUPacked &second) {
  unsigned long od, nd;
  unsigned long id, sd;
  float cpu_use = 0.f;
  od = (unsigned long)(first.user + first.nice + first.system + first.idle);      //第一次(用户+优先级+系统+空闲)
  nd = (unsigned long)(second.user + second.nice + second.system + second.idle);  //第二次（用户+优先级+系统+空闲）

  id = (unsigned long)(second.user - first.user);      //用户第一次和第二次的时间之差
  sd = (unsigned long)(second.system - first.system);  //系统第一次和第二次的时间之差
  if ((nd - od) != 0)
    cpu_use = ((sd + id) * 100.0) / (nd - od) * 1.0;  //((用户+系统)乘100)/(第一次和第二次的时间差)
  else
    cpu_use = 0;
  return cpu_use;
}

float BCommon::GetMemoryUsageRatio() {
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

float BCommon::GetMemoryUsageRatio1() {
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

  useRatio = memUse * 100.0 / memTotal;
  std::cout << "useRatio1:" << useRatio << std::endl;
  return useRatio;
}

float BCommon::GetDiskUsageRatio() {
  struct statfs sfs;
  float disk_have = 0.f;
  int ret = statfs("/", &sfs);
  disk_have = (sfs.f_blocks - sfs.f_bfree) * 100 * 1.0 / (sfs.f_blocks - sfs.f_bfree + sfs.f_bavail) * 1.0 + 1;
  return disk_have;
}

//格式:YYYY-MM-DD hh:mm:ss
std::string BCommon::GetLocalTime() {
  auto now = std::chrono::system_clock::now();
  auto tt = std::chrono::system_clock::to_time_t(now);
  auto tm = *std::localtime(&tt);
  char buf[32] = {0};
  std::strftime(buf, 32, "%Y-%m-%d %H:%M:%S", &tm);
  return std::string(buf);
}

int BCommon::GetRegisterInfo(FUSRegisterInfo &registerInfo) {
  if (!FileExist(m_registerPath)) {
    Error("{} not exst!", m_registerPath);
    return NOT_EXIST_ERROR;
  }

  nlohmann::json jsCfg;
  std::ifstream file(m_registerPath);
  if (!file.is_open()) {
    Error("{} open ftpconfig not exit!", m_registerPath);
    return RULE_PARSE_ERROR;
  }

  try {
    file >> jsCfg;
    if (jsCfg.is_discarded()) {
      Error("{} parse json error", m_registerPath);
      return RULE_PARSE_ERROR;
    }
    auto jsRgister = jsCfg["registerInfo"];
    if (jsRgister.contains("userName"))
      registerInfo.name = jsRgister["userName"].get<std::string>();
    else
      return RULE_PARSE_ERROR;

    if (jsRgister.contains("pwd"))
      registerInfo.pwd = jsRgister["pwd"].get<std::string>();
    else
      return RULE_PARSE_ERROR;

    if (jsRgister.contains("fsuId"))
      registerInfo.fsuId = jsRgister["fsuId"].get<std::string>();
    else
      return RULE_PARSE_ERROR;

    if (jsRgister.contains("fsuIp"))
      registerInfo.fsuIp = jsRgister["fsuIp"].get<std::string>();
    else
      return RULE_PARSE_ERROR;

    if (jsRgister.contains("fsuMac"))
      registerInfo.fsuMac = jsRgister["fsuMac"].get<std::string>();
    else
      return RULE_PARSE_ERROR;

    if (jsRgister.contains("fsuVer"))
      registerInfo.fsuVer = jsRgister["fsuVer"].get<std::string>();
    else
      return RULE_PARSE_ERROR;

    if (jsRgister.contains("siteId"))
      registerInfo.siteId = jsRgister["siteId"].get<std::string>();
    else
      return RULE_PARSE_ERROR;

    if (jsRgister.contains("siteName"))
      registerInfo.siteName = jsRgister["siteName"].get<std::string>();
    else
      return RULE_PARSE_ERROR;

    if (jsRgister.contains("roomId"))
      registerInfo.roomId = jsRgister["roomId"].get<std::string>();
    else
      return RULE_PARSE_ERROR;

    if (jsRgister.contains("roomName"))
      registerInfo.roomName = jsRgister["roomName"].get<std::string>();
    else
      return RULE_PARSE_ERROR;

  } catch (const std::exception &e) {
    Error("parse register_config error:{}", e.what());
    return RULE_PARSE_ERROR;
  }
  return SUCCESS_X;
}

int BCommon::SetRegisterInfo(const FUSRegisterInfo &registerInfo) {
  nlohmann::json jsRegCfg;
  nlohmann::json jsInfo;
  jsInfo["userName"] = registerInfo.name;
  jsInfo["pwd"] = registerInfo.pwd;
  jsInfo["fsuId"] = registerInfo.fsuId;
  jsInfo["fsuIp"] = registerInfo.fsuIp;
  jsInfo["fsuMac"] = registerInfo.fsuMac;
  jsInfo["fsuVer"] = registerInfo.fsuVer;
  jsInfo["siteId"] = registerInfo.siteId;
  jsInfo["siteName"] = registerInfo.siteName;
  jsInfo["roomId"] = registerInfo.roomId;
  jsInfo["roomName"] = registerInfo.roomName;
  jsRegCfg["registerInfo"] = jsInfo;

  //生成一个默认json文件
  std::ofstream outfile(m_registerPath.c_str());
  outfile << std::setw(4) << jsRegCfg << std::endl;
  return SUCCESS_X;
}

int BCommon::GetUpdateInterval(UpdateInterval &interval) {
  if (!FileExist(m_intervalPath)) {
    Error("{} not exst!", m_intervalPath);
    return NOT_EXIST_ERROR;
  }

  nlohmann::json jsCfg;
  std::ifstream file(m_intervalPath);
  if (!file.is_open()) {
    Error("open ftpconfig not exit!");
    return RULE_PARSE_ERROR;
  }

  try {
    file >> jsCfg;
    if (jsCfg.is_discarded()) {
      Error("parse json error");
      return RULE_PARSE_ERROR;
    }
    if (jsCfg.contains("userName"))
      interval.interval = jsCfg["interval"].get<int>();
    else
      return RULE_PARSE_ERROR;

  } catch (const std::exception &e) {
    Error("parse ftpconfig error:{}", e.what());
    return RULE_PARSE_ERROR;
  }
  return SUCCESS_X;
}

int BCommon::SetUpdateInterval(const UpdateInterval &interval) {
  nlohmann::json jsCfg;
  jsCfg["interval"] = interval.interval;

  //生成一个默认json文件
  std::ofstream outfile(m_intervalPath.c_str());
  outfile << std::setw(4) << jsCfg << std::endl;
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother
