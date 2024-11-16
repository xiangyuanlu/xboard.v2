
#include "localosboard.h"

#include <arpa/inet.h>
#include <net/if.h>
#include <sys/ioctl.h>

#include <chrono>
#include <iostream>
#include <thread>

#include "CommonConvert.h"
#include "log/log.h"
#include "spot_value_manager.h"
#define SYSTEM_DF_INFO "/localos_dirinfo.txt"
#define SYSTEM_TOP_INFO "/localos_topinfo.txt"

LocalOSBoard::LocalOSBoard() {
  limit_interval = 1000;
  bQuit = true;
}

LocalOSBoard::~LocalOSBoard() {
  Info("~LocalOSBoard Start ...");
  StopThread();
}

void LocalOSBoard::SetTempFolder(std::string folder) {
  systemDFInfoFile = folder + SYSTEM_DF_INFO;
  systemTopInfoFile = folder + SYSTEM_TOP_INFO;
}

void LocalOSBoard::AddSpotCmdInfo(uint spotId, std::string resourceId,
                                  std::string cmdInfo) {
  Debug("{} {} {}", spotId, resourceId, cmdInfo);
  auto spot = spotInfoMap.find(cmdInfo);
  if (spot == spotInfoMap.end()) {
    auto spotInfo = std::make_shared<SpotCmdInfoRef>();
    spotInfo->id = spotId;
    spotInfo->resource_id = resourceId;
    spotInfo->cmdInfo = cmdInfo;
    spotInfoMap[cmdInfo] = spotInfo;
  }

  int iPos = cmdInfo.find("DIR_");
  if (iPos == 0) {
    std::vector<std::string> itemVec;
    Trim(cmdInfo);
    StrSplit(cmdInfo, "_", itemVec);
    if (itemVec.size() != 3) {
      return;
    }
    if (std::find(dirVec.begin(), dirVec.end(), itemVec[1]) == dirVec.end()) {
      dirVec.push_back(itemVec[1]);
    }
  }
}

void LocalOSBoard::StartThread() {
  Error("LocalOSBoard StartThread ...");
  if (bQuit == false) {
    return;
  }

  bQuit = false;
  trapThread = std::thread(&LocalOSBoard::WorkProc, this, (""));
}

void LocalOSBoard::StopThread() {
  Error("LocalOSBoard StopThread ...");

  if (!bQuit) {
    bQuit = true;
    if (trapThread.joinable()) {
      trapThread.join();
    }
  }
}
//采集线程
// param是输入agent的信息,即command
void LocalOSBoard::WorkProc(std::string params) {
  Info("LocalOSBoard WorkProc ...");
  Info("limit_interval = {} ", limit_interval);

  bool bFirst = true;

  while (true) {
    std::this_thread::sleep_for(std::chrono::milliseconds(limit_interval));

    if (bQuit) {
      break;
    }

    DoWork(bFirst);
    bFirst = false;
  }
  Error("LocalOSBoard WorkProc Quit!");
}

void LocalOSBoard::DoWork(bool bFirst) {
  Info("DoWork ...");
  std::map<std::string, std::string> valMap;
  if (bFirst) {
    GetOSInfo(valMap);
    GetCpuInfo(valMap);
    GetNetcardInfo(valMap);
  }
  GetSystime(valMap);
  GetRuntime(valMap);
  GetMemInfo(valMap);
  GetCpuUsedInfo(valMap);
  GetDirInfo(valMap);

  GetNetcardUsedInfo(valMap);

  SetValToSpotValueManager(valMap);

  valMap.clear();
}

void LocalOSBoard::SetValToSpotValueManager(
    std::map<std::string, std::string> valMap) {
  if (valMap.size() == 0) {
    Error("valMap is null !");
    return;
  }

  SpotValue brdVal;
  brdVal.resource_id = boardId;
  brdVal.status = XbrotherStatus::Normal;
  brdVal.value = std::to_string((int)brdVal.status);
  brdVal.timestamp = std::time(nullptr);

  std::vector<SpotValue> valList;

  for (auto iter = valMap.begin(); iter != valMap.end(); iter++) {
    // printf("%s = %s \n", iter->first.c_str(), iter->second.c_str());
    auto cmdInfo = spotInfoMap.find(iter->first);
    if (cmdInfo == spotInfoMap.end()) {
      Debug("{} is not config !", iter->first);
    } else {
      SpotValue spotVal;

      spotVal.id = cmdInfo->second->id;
      spotVal.resource_id = cmdInfo->second->resource_id;
      spotVal.status = XbrotherStatus::Normal;
      spotVal.value = iter->second;
      spotVal.timestamp = std::time(nullptr);
      valList.push_back(spotVal);
      Debug("{} {} {} {}", spotVal.id, spotVal.resource_id, iter->first,
            spotVal.value);
    }
  }

  SpotValueManager::Instance().AddValue(brdVal, valList);
}

void LocalOSBoard::GetSystime(std::map<std::string, std::string>& valMap) {
  time_t curTime;
  struct tm* ptmInfo;
  std::time(&curTime);
  ptmInfo = localtime(&curTime);
  char szBuf[50] = {0};
  memset(szBuf, 0, sizeof(szBuf));
  snprintf(szBuf, sizeof(szBuf), "%04d-%02d-%02d %02d:%02d:%02d", ptmInfo->tm_year + 1900,
           ptmInfo->tm_mon + 1, ptmInfo->tm_mday, ptmInfo->tm_hour,
           ptmInfo->tm_min, ptmInfo->tm_sec);
  std::string strTime = szBuf;
  valMap["SYS_1"] = strTime;
}

void LocalOSBoard::GetRuntime(std::map<std::string, std::string>& valMap) {
  // Info("GetRuntime ...");
  FILE* fp = fopen("/proc/uptime", "r");
  if (fp == NULL) return;

  char szBuf[100] = {0};
  if (!feof(fp)) {
    memset(szBuf, 0, sizeof(szBuf));
    fgets(szBuf, sizeof(szBuf) - 1, fp);
    // printf("%s\n", szBuf);
  }
  fclose(fp);
  std::string strTime = szBuf;
  std::size_t iPos = strTime.find(' ', 0);
  if (iPos > 0) {
    strTime = strTime.substr(0, iPos);
    int32_t iTime = std::atoi(strTime.c_str());
    int32_t iDay = iTime / 86400;
    int32_t iHour = (iTime % 86400) / 3600;
    int32_t iMinute = (iTime % 3600) / 60;
    int32_t iSecond = iTime % 60;

    memset(szBuf, 0, sizeof(szBuf));
    snprintf(szBuf, sizeof(szBuf), "%d:%02d:%02d:%02d", iDay, iHour, iMinute, iSecond);
    strTime = szBuf;
    valMap["SYS_2"] = strTime;
  }
}

void LocalOSBoard::GetOSInfo(std::map<std::string, std::string>& valMap) {
  std::string strTmp = "";
  char szBuf[100] = {0};
  putenv("LD_LIBRARY_PATH=/lib");
  FILE* fp = popen("uname -o", "r");
  if (fp != NULL) {
    memset(szBuf, 0, sizeof(szBuf));
    fgets(szBuf, sizeof(szBuf) - 1, fp);

    pclose(fp);
    strTmp = szBuf;
    valMap["SYS_3"] = strTmp;
  }

  fp = popen("uname -s", "r");
  if (fp != NULL) {
    memset(szBuf, 0, sizeof(szBuf));
    fgets(szBuf, sizeof(szBuf) - 1, fp);

    pclose(fp);
    strTmp = szBuf;
    valMap["SYS_4"] = strTmp;
  }

  fp = popen("uname -r", "r");
  if (fp != NULL) {
    memset(szBuf, 0, sizeof(szBuf));
    fgets(szBuf, sizeof(szBuf) - 1, fp);

    pclose(fp);
    strTmp = szBuf;
    valMap["SYS_5"] = strTmp;
  }
  putenv("LD_LIBRARY_PATH=/xbrother/app/lib:/xbrother/app/usr/lib");
}

void LocalOSBoard::GetCoreInfo(std::map<std::string, std::string>& valMap) {
  // Info("GetCoreInfo ...");
  FILE* fp = fopen("/etc/redhat-release", "r");
  if (fp == NULL) return;

  char szBuf[1000] = {0};
  if (!feof(fp)) {
    memset(szBuf, 0, sizeof(szBuf));
    fgets(szBuf, sizeof(szBuf) - 1, fp);
    // printf("%s", szBuf);
    Debug("{}", szBuf);
  }
  fclose(fp);

  std::string strBuf = szBuf;
  std::size_t iPos = strBuf.find("release");
  if (iPos < 0) {
    return;
  }
  std::string strTmp = strBuf.substr(0, iPos);
  valMap["SYS_4"] = strTmp;

  strBuf = strBuf.substr(iPos);
  iPos = strBuf.find(" ");
  if (iPos < 0) {
    return;
  }
  strTmp = strBuf.substr(iPos + 1);
  strTmp.erase(strTmp.end() - 1);
  valMap["SYS_5"] = strTmp;
}

void LocalOSBoard::GetCpuInfo(std::map<std::string, std::string>& valMap) {
  // Debug("GetCpuInfo ...");
  FILE* fp = fopen("/proc/cpuinfo", "r");
  if (fp == NULL) return;

  uint32_t iCount = 0;
  std::string cpuModelName = "";
  char szBuf[1000] = {0};
  while (!feof(fp)) {
    memset(szBuf, 0, sizeof(szBuf));
    fgets(szBuf, sizeof(szBuf) - 1, fp);
    // printf("%s", szBuf);
    Debug("{}", szBuf);
    std::string strTmp = szBuf;
    std::size_t iPos = strTmp.find("processor");
    if (iPos != std::string::npos) {
      iCount++;
    }
    iPos = strTmp.find("model name");
    if (iPos != std::string::npos) {
      iPos = strTmp.find(":");
      cpuModelName = strTmp.substr(iPos + 1);
      cpuModelName.erase(cpuModelName.end() - 1);
    }
  }
  fclose(fp);

  valMap["CPU_1"] = std::to_string(iCount);
  // valMap["CPU_2"] = cpuModelName;
}

void LocalOSBoard::Parse_Cpu(std::string strTmp,
                             std::map<std::string, std::string>& valMap) {
  int iPos = strTmp.find(":");
  strTmp = strTmp.substr(iPos + 1);
  std::vector<std::string> itemVec;
  Trim(strTmp);
  StrSplit(strTmp, ",", itemVec);
  if (itemVec.size() == 8) {
    strTmp = itemVec[0];
    strTmp.erase(strTmp.find("us"));
    valMap["CPU_3"] = strTmp;

    strTmp = itemVec[1];
    strTmp.erase(strTmp.find("sy"));

    valMap["CPU_4"] = strTmp;

    strTmp = itemVec[3];
    strTmp.erase(strTmp.find("id"));
    valMap["CPU_6"] = strTmp;

    strTmp = itemVec[4];
    strTmp.erase(strTmp.find("wa"));
    valMap["CPU_7"] = strTmp;
  }
}

std::string LocalOSBoard::IntStr2FloatStr(std::string intStr, float fConversion,
                                          int iType) {
  double dVal = std::atoll(intStr.c_str()) / fConversion;
  char szBuf[50] = {0};
  char szBuf0[50] = {0};
  std::snprintf(szBuf0, sizeof(szBuf0), "%s.%d%s", "%", iType, "f");
  std::snprintf(szBuf, sizeof(szBuf), szBuf0, dVal);
  return std::string(szBuf);
}

void LocalOSBoard::Parse_Mem(std::string strTmp, float fConversion,
                             std::map<std::string, std::string>& valMap) {
  int iPos = strTmp.find(":");
  strTmp = strTmp.substr(iPos + 1);
  std::vector<std::string> itemVec;
  Trim(strTmp);
  StrSplit(strTmp, ",", itemVec);
  if (itemVec.size() == 4) {
    strTmp = itemVec[0];
    iPos = strTmp.find(" ");

    valMap["MEM_3"] = IntStr2FloatStr(strTmp.substr(iPos), fConversion, 2);

    strTmp = itemVec[1];
    iPos = strTmp.find(" ");
    valMap["MEM_1"] = IntStr2FloatStr(strTmp.substr(iPos), fConversion, 2);

    strTmp = itemVec[2];
    iPos = strTmp.find(" ");
    valMap["MEM_2"] = IntStr2FloatStr(strTmp.substr(iPos), fConversion, 2);

    int iTotal = std::atoi(valMap["MEM_3"].c_str());
    int iUsed = std::atoi(valMap["MEM_1"].c_str());
    float pre = ((float)iUsed / iTotal) * 100;
    valMap["MEM_4"] = std::to_string(pre);

    strTmp = itemVec[3];
    iPos = strTmp.find(" ");
    valMap["MEM_5"] = IntStr2FloatStr(strTmp.substr(iPos), fConversion, 2);
  }
}

void LocalOSBoard::Parse_Swap(std::string strTmp, float fConversion,
                              std::map<std::string, std::string>& valMap) {
  strTmp.replace(strTmp.find("used."), 5, "used,");
  int iPos = strTmp.find(":");
  strTmp = strTmp.substr(iPos + 1);
  std::vector<std::string> itemVec;
  Trim(strTmp);
  StrSplit(strTmp, ",", itemVec);
  if (itemVec.size() == 4) {
    strTmp = itemVec[0];
    iPos = strTmp.find(" ");
    valMap["CHA_3"] = IntStr2FloatStr(strTmp.substr(iPos), fConversion, 2);

    strTmp = itemVec[1];
    iPos = strTmp.find(" ");
    valMap["CHA_1"] = IntStr2FloatStr(strTmp.substr(iPos), fConversion, 2);

    strTmp = itemVec[2];
    iPos = strTmp.find(" ");
    valMap["CHA_2"] = IntStr2FloatStr(strTmp.substr(iPos), fConversion, 2);

    int iTotal = std::atoi(valMap["CHA_3"].c_str());
    int iUsed = std::atoi(valMap["CHA_1"].c_str());
    float pre = ((float)iUsed / iTotal) * 100;
    valMap["CHA_4"] = std::to_string(pre);
  }
}

void LocalOSBoard::GetCpuUsedInfo(std::map<std::string, std::string>& valMap) {
  // Debug("GetCpuUsedInfo ...");

  std::string strBuf0 = "";
  std::string strBuf1 = "";

  char szBuf[200] = {0};

  FILE* fp = fopen("/proc/stat", "r");
  if (fp == NULL) return;
  if (!feof(fp)) {
    memset(szBuf, 0, sizeof(szBuf));
    fgets(szBuf, sizeof(szBuf) - 1, fp);
    // printf("%s", szBuf);
    strBuf0 = szBuf;
  }
  fclose(fp);
  std::this_thread::sleep_for(std::chrono::milliseconds(100));

  fp = fopen("/proc/stat", "r");
  if (fp == NULL) return;
  if (!feof(fp)) {
    memset(szBuf, 0, sizeof(szBuf));
    fgets(szBuf, sizeof(szBuf) - 1, fp);
    // printf("%s", szBuf);
    strBuf1 = szBuf;
  }
  fclose(fp);

  int64_t cpu0[7], cpu1[7];
  std::string strTmp = "";
  std::size_t iPos = strBuf0.find(" ");
  if (iPos != std::string::npos) {
    strBuf0 = strBuf0.substr(iPos + 1);
    strBuf0 = TrimLeft(strBuf0);
  }
  for (int i = 0; i < 7; i++) {
    iPos = strBuf0.find(" ");
    if (iPos != std::string::npos) {
      strTmp = strBuf0.substr(0, iPos);
      strBuf0 = strBuf0.substr(iPos + 1);
      cpu0[i] = std::atoll(strTmp.c_str());
      // Info("d0 {} = {}", i, cpu0[i]);
      strBuf0 = TrimLeft(strBuf0);
    }
  }

  iPos = strBuf1.find(" ");
  if (iPos != std::string::npos) {
    strBuf1 = strBuf1.substr(iPos + 1);
    strBuf1 = TrimLeft(strBuf1);
  }
  for (int i = 0; i < 7; i++) {
    iPos = strBuf1.find(" ");
    if (iPos != std::string::npos) {
      strTmp = strBuf1.substr(0, iPos);
      strBuf1 = strBuf1.substr(iPos + 1);
      cpu1[i] = std::atoll(strTmp.c_str());
      // Info("d1 {} = {}", i, cpu1[i]);
      strBuf1 = TrimLeft(strBuf1);
    }
  }

  int64_t d0 =
      cpu0[0] + cpu0[1] + cpu0[2] + cpu0[3] + cpu0[4] + cpu0[5] + cpu0[6];
  int64_t d1 =
      cpu1[0] + cpu1[1] + cpu1[2] + cpu1[3] + cpu1[4] + cpu1[5] + cpu1[6];

  float dd = (float)(d1 - d0);
  if (dd == 0) {
    valMap["CPU_2"] = "0%";
    valMap["CPU_3"] = "0%";
    valMap["CPU_4"] = "0%";
    valMap["CPU_5"] = "100%";
    valMap["CPU_6"] = "0%";
  } else {
    int64_t t = (cpu1[0] + cpu1[1]) - (cpu0[0] + cpu0[1]);
    valMap["CPU_2"] = IntStr2FloatStr(std::to_string(t), dd / 100, 2) + "%";
    t = cpu1[2] - cpu0[2];
    valMap["CPU_3"] = IntStr2FloatStr(std::to_string(t), dd / 100, 2) + "%";
    t = cpu1[1] - cpu0[1];
    valMap["CPU_4"] = IntStr2FloatStr(std::to_string(t), dd / 100, 2) + "%";
    t = cpu1[3] - cpu0[3];
    valMap["CPU_5"] = IntStr2FloatStr(std::to_string(t), dd / 100, 2) + "%";
    t = cpu1[4] - cpu0[4];
    valMap["CPU_6"] = IntStr2FloatStr(std::to_string(t), dd / 100, 2) + "%";
  }
}

void LocalOSBoard::GetMemInfo(std::map<std::string, std::string>& valMap) {
  // Debug("GetMemInfo ...");
  FILE* fp = fopen("/proc/meminfo", "r");
  if (fp == NULL) return;

  int iTotal = 0;
  int iFree = 0;
  int iTotalSwap = 0;
  int iFreeSwap = 0;

  char szBuf[100] = {0};
  while (!feof(fp)) {
    memset(szBuf, 0, sizeof(szBuf));
    fgets(szBuf, sizeof(szBuf) - 1, fp);
    // printf("%s", szBuf);
    std::string strTmp = szBuf;
    std::size_t iPos = strTmp.find("MemTotal");
    if (iPos != std::string::npos) {
      iPos = strTmp.find(":");
      strTmp = strTmp.substr(iPos + 1);
      strTmp.erase(strTmp.end() - 1);
      strTmp = TrimLeft(strTmp);
      valMap["MEM_3"] = strTmp;
      iPos = strTmp.find(" ");
      iTotal = std::atoi(strTmp.substr(0, iPos).c_str());
    }
    iPos = strTmp.find("MemAvailable");
    if (iPos != std::string::npos) {
      iPos = strTmp.find(":");
      strTmp = strTmp.substr(iPos + 1);
      strTmp.erase(strTmp.end() - 1);
      strTmp = TrimLeft(strTmp);
      valMap["MEM_2"] = strTmp;
      iPos = strTmp.find(" ");
      iFree = std::atoi(strTmp.substr(0, iPos).c_str());
    }

    iPos = strTmp.find("Slab");
    if (iPos != std::string::npos) {
      iPos = strTmp.find(":");
      strTmp = strTmp.substr(iPos + 1);
      strTmp.erase(strTmp.end() - 1);
      strTmp = TrimLeft(strTmp);
      valMap["MEM_5"] = strTmp;
    }
    iPos = strTmp.find("SwapTotal");
    if (iPos != std::string::npos) {
      iPos = strTmp.find(":");
      strTmp = strTmp.substr(iPos + 1);
      strTmp.erase(strTmp.end() - 1);
      strTmp = TrimLeft(strTmp);
      valMap["CHA_3"] = strTmp;
      iPos = strTmp.find(" ");
      iTotalSwap = std::atoi(strTmp.substr(0, iPos).c_str());
    }
    iPos = strTmp.find("SwapFree");
    if (iPos != std::string::npos) {
      iPos = strTmp.find(":");
      strTmp = strTmp.substr(iPos + 1);
      strTmp.erase(strTmp.end() - 1);
      strTmp = TrimLeft(strTmp);
      valMap["CHA_2"] = strTmp;
      iPos = strTmp.find(" ");
      iFreeSwap = std::atoi(strTmp.substr(0, iPos).c_str());
    }
  }
  fclose(fp);

  {
    int iUsed = iTotal - iFree;
    valMap["MEM_1"] = std::to_string(iUsed) + " kB";

    if (iTotal != 0) {
      valMap["MEM_4"] =
          IntStr2FloatStr(std::to_string(iUsed), iTotal / 100, 2) + "%";
    } else {
      valMap["MEM_4"] = "0%";
    }
  }

  {
    int iUsed = iTotalSwap - iFreeSwap;
    valMap["CHA_1"] = std::to_string(iUsed) + " kB";

    if (iTotal != 0) {
      valMap["CHA_4"] =
          IntStr2FloatStr(std::to_string(iUsed), iTotal / 100, 2) + "%";
    } else {
      valMap["CHA_4"] = "0%";
    }
  }
}

void LocalOSBoard::GetTop(std::map<std::string, std::string>& valMap) {
  char szCmd[100] = {0};
  // system("top -n 1 >> /root/topinfo.txt");
  memset(szCmd, 0, sizeof(szCmd));
  snprintf(szCmd, sizeof(szCmd), "top -n 1 |grep Cpu");
  Info("{}", szCmd);
  putenv("LD_LIBRARY_PATH=/lib");
  FILE* fp = popen(szCmd, "r");
  if (fp == NULL) {
    Error("popen error!");
    putenv("LD_LIBRARY_PATH=/xbrother/app/lib:/xbrother/app/usr/lib");
    return;
  }
  putenv("LD_LIBRARY_PATH=/xbrother/app/lib:/xbrother/app/usr/lib");
  char szBuf[1000] = {0};
  memset(szBuf, 0, sizeof(szBuf));
  while (fgets(szBuf, sizeof(szBuf) - 1, fp) != 0) {
    printf("%s", szBuf);
    Info("{}", szBuf);
    /*std::string strTmp = szBuf;
    Info("{}", strTmp);
    int iPos = strTmp.find("%Cpu(s)");
    if (iPos >= 0) {
      Parse_Cpu(strTmp, valMap);
    }

    iPos = strTmp.find("KiB Mem");
    if (iPos == 0) {
      Parse_Mem(strTmp, 1024, valMap);
    }

    iPos = strTmp.find("MiB Mem");
    if (iPos >= 0) {
      Parse_Mem(strTmp, 1, valMap);
    }

    iPos = strTmp.find("KiB Swap");
    if (iPos >= 0) {
      Parse_Swap(strTmp, 1024, valMap);
    }

    iPos = strTmp.find("MiB Swap");
    if (iPos >= 0) {
      Parse_Swap(strTmp, 1, valMap);
    }*/
    memset(szBuf, 0, sizeof(szBuf));
  }
  pclose(fp);
  putenv("LD_LIBRARY_PATH=/lib");
  fp = popen("ls -al", "r");
  if (fp == NULL) {
    Error("popen error!");
    putenv("LD_LIBRARY_PATH=/xbrother/app/lib:/xbrother/app/usr/lib");
    return;
  }
  memset(szBuf, 0, sizeof(szBuf));
  while (fgets(szBuf, sizeof(szBuf) - 1, fp) != 0) {
    printf("%s", szBuf);
    Info("{}", szBuf);

    memset(szBuf, 0, sizeof(szBuf));
  }
  pclose(fp);
  putenv("LD_LIBRARY_PATH=/xbrother/app/lib:/xbrother/app/usr/lib");
}

void LocalOSBoard::GetDirInfo(std::map<std::string, std::string>& valMap) {
  char szCmd[100] = {0};
  for (size_t i = 0; i < dirVec.size(); i++) {
    auto strDir = dirVec[i];
    memset(szCmd, 0, sizeof(szCmd));
    snprintf(szCmd, sizeof(szCmd), "df -h %s >> %s", strDir.c_str(), systemDFInfoFile.c_str());
    // printf("%s\n", szCmd);
    putenv("LD_LIBRARY_PATH=/lib");
    system(szCmd);
    putenv("LD_LIBRARY_PATH=/xbrother/app/lib:/xbrother/app/usr/lib");

    FILE* fp = fopen(systemDFInfoFile.c_str(), "r");
    if (fp == NULL) return;

    char szBuf[1000] = {0};
    if (!feof(fp)) {
      memset(szBuf, 0, sizeof(szBuf));
      fgets(szBuf, sizeof(szBuf) - 1, fp);
      memset(szBuf, 0, sizeof(szBuf));
      fgets(szBuf, sizeof(szBuf) - 1, fp);
      // printf("%s", szBuf);
    }
    fclose(fp);

    remove(systemDFInfoFile.c_str());

    std::string strBuf = szBuf;
    std::string strKey = "DIR_" + strDir + "_1";
    valMap[strKey] = strDir;

    // Filesystem              1K-blocks     Used Available Use% Mounted on
    // /dev/mapper/centos-root  52403200 20414860  31988340  39% /
    int iPos = strBuf.find(" ");
    if (iPos > 0) {
      strKey = "DIR_" + strDir + "_6";
      valMap[strKey] = strBuf.substr(0, iPos);
      strBuf = strBuf.substr(iPos);
      strBuf = TrimLeft(strBuf);
    }

    iPos = strBuf.find(" ");
    if (iPos > 0) {
      strKey = "DIR_" + strDir + "_2";
      valMap[strKey] = strBuf.substr(0, iPos);
      strBuf = strBuf.substr(iPos);
      strBuf = TrimLeft(strBuf);
    }

    iPos = strBuf.find(" ");
    if (iPos > 0) {
      strKey = "DIR_" + strDir + "_3";
      valMap[strKey] = strBuf.substr(0, iPos);
      strBuf = strBuf.substr(iPos);
      strBuf = TrimLeft(strBuf);
    }

    iPos = strBuf.find(" ");
    if (iPos > 0) {
      strKey = "DIR_" + strDir + "_4";
      valMap[strKey] = strBuf.substr(0, iPos);
      strBuf = strBuf.substr(iPos);
      strBuf = TrimLeft(strBuf);
    }

    iPos = strBuf.find(" ");
    if (iPos > 0) {
      strKey = "DIR_" + strDir + "_5";
      valMap[strKey] = strBuf.substr(0, iPos);
    }
  }
}

void LocalOSBoard::GetNetcardInfo(std::map<std::string, std::string>& valMap) {
  int iNetCount = 0;
  struct ifreq buf[16];
  struct ifconf ifc;
  struct ifreq ifrcopy;
  char szBuf[50];

  int fd = socket(AF_INET, SOCK_DGRAM, 0);
  if (fd < 0) {
    Error("GetNetcardInfo Failed! socket error");
    return;
  }

  netcardMap.clear();
  ifc.ifc_len = sizeof(buf);
  ifc.ifc_ifcu.ifcu_buf = (caddr_t)buf;
  if (!ioctl(fd, SIOCGIFCONF, (char*)&ifc)) {
    iNetCount = ifc.ifc_len / sizeof(struct ifreq);
    std::string strKey = "";
    std::string strVal = "";
    while (iNetCount-- > 0) {
      // device name
      strKey = "NET_" + std::to_string(iNetCount);
      strVal = buf[iNetCount].ifr_ifrn.ifrn_name;
      // Info("{} {}", strKey, strVal);
      netcardMap[strVal] = strKey;

      valMap[strKey + "_1"] = strVal;

      ifrcopy = buf[iNetCount];
      if (ioctl(fd, SIOCGIFFLAGS, &ifrcopy)) {
        continue;
      }
      // the ip of this interface
      if (!ioctl(fd, SIOCGIFADDR, (char*)(&buf[iNetCount]))) {
        memset(szBuf, 0, sizeof(szBuf));

        snprintf(szBuf, sizeof(szBuf), "%s",
                 (char*)inet_ntoa(
                     ((struct sockaddr_in*)&(buf[iNetCount].ifr_ifru.ifru_addr))
                         ->sin_addr));
        strVal = szBuf;
        valMap[strKey + "_2"] = strVal;
      }
      // the mac of this interface
      if (!ioctl(fd, SIOCGIFHWADDR, (char*)(&buf[iNetCount]))) {
        memset(szBuf, 0, sizeof(szBuf));
        snprintf(szBuf, sizeof(szBuf), "%02x:%02x:%02x:%02x:%02x:%02x",
                 (u_char)buf[iNetCount].ifr_ifru.ifru_hwaddr.sa_data[0],
                 (u_char)buf[iNetCount].ifr_ifru.ifru_hwaddr.sa_data[1],
                 (u_char)buf[iNetCount].ifr_ifru.ifru_hwaddr.sa_data[2],
                 (u_char)buf[iNetCount].ifr_ifru.ifru_hwaddr.sa_data[3],
                 (u_char)buf[iNetCount].ifr_ifru.ifru_hwaddr.sa_data[4],
                 (u_char)buf[iNetCount].ifr_ifru.ifru_hwaddr.sa_data[5]);
        strVal = szBuf;
        valMap[strKey + "_3"] = strVal;
      }
      // the subnet mask of this interface
      if (!ioctl(fd, SIOCGIFNETMASK, (char*)(&buf[iNetCount]))) {
        memset(szBuf, 0, sizeof(szBuf));

        snprintf(szBuf, sizeof(szBuf), "%s",
                 (char*)inet_ntoa(((struct sockaddr_in*)&(
                                       buf[iNetCount].ifr_ifru.ifru_netmask))
                                      ->sin_addr));
        strVal = szBuf;
        valMap[strKey + "_4"] = strVal;
      }
      // the broad address of this interface
      if (!ioctl(fd, SIOCGIFBRDADDR, (char*)(&buf[iNetCount]))) {
        memset(szBuf, 0, sizeof(szBuf));

        snprintf(szBuf, sizeof(szBuf), "%s",
                 (char*)inet_ntoa(((struct sockaddr_in*)&(
                                       buf[iNetCount].ifr_ifru.ifru_broadaddr))
                                      ->sin_addr));
        strVal = szBuf;
        valMap[strKey + "_5"] = strVal;
      }
    }
  }

  // close(fd);
}

void LocalOSBoard::GetNetcardUsedInfo(
    std::map<std::string, std::string>& valMap) {
  FILE* fp = fopen("/proc/net/dev", "r");
  if (fp == NULL) return;

  char szBuf[200] = {0};
  fgets(szBuf, sizeof(szBuf) - 1, fp);
  fgets(szBuf, sizeof(szBuf) - 1, fp);

  while (!feof(fp)) {
    memset(szBuf, 0, sizeof(szBuf));
    fgets(szBuf, sizeof(szBuf) - 1, fp);
    // printf("%s", szBuf);
    std::string strBuf = szBuf;
    // Info("{}", strBuf);
    std::size_t iPos = strBuf.find(":");
    if (iPos != std::string::npos) {
      std::string strName = strBuf.substr(0, iPos);
      strName = TrimLeft(strName);
      strBuf = strBuf.substr(iPos + 1);
      strBuf = TrimLeft(strBuf);

      auto cmdInfo = netcardMap.find(strName);
      if (cmdInfo == netcardMap.end()) {
        Error("{} is not config !", strName);
        continue;
      } else {
        std::string strTmp = "";
        std::vector<std::string> llVec;
        while (true) {
          iPos = strBuf.find(" ");
          if (iPos == std::string::npos) {
            llVec.push_back(strBuf);
            break;
          }
          strTmp = strBuf.substr(0, iPos);
          llVec.push_back(strTmp);
          strBuf = strBuf.substr(iPos + 1);
          strBuf = TrimLeft(strBuf);
        }
        if (llVec.size() != 16) {
          Error("{} format error !", strName);
          continue;
        }

        strTmp = llVec[0];
        valMap[netcardMap[strName] + "_6"] = strTmp;

        strTmp = llVec[8];
        valMap[netcardMap[strName] + "_7"] = strTmp;
      }
    }
  }
  fclose(fp);
}
