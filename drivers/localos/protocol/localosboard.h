
#ifndef LOCALOSBOARD_H
#define LOCALOSBOARD_H

#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

class LocalOSBoard {
  struct SpotCmdInfoRef {
    uint id;
    std::string cmdInfo;
    std::string resource_id;
  };

 public:
  static LocalOSBoard *Instance() {
    static LocalOSBoard localosboard;
    return &localosboard;
  }

  void StartThread();
  void StopThread();

  void AddSpotCmdInfo(uint spotId, std::string resource_id,
                      std::string cmdInfo);
  void SetTempFolder(std::string folder);
  void SetBoardId(std::string id) { boardId = id; };
  void SetLimitInterval(uint limitIinterval) {
    limit_interval = limitIinterval;
  };

 private:
  LocalOSBoard();
  ~LocalOSBoard();

  void DoWork(bool bFirst);
  void WorkProc(std::string params);

  void SetValToSpotValueManager(std::map<std::string, std::string> valMap);

  void GetSystime(std::map<std::string, std::string> &valMap);
  void GetRuntime(std::map<std::string, std::string> &valMap);
  void GetOSInfo(std::map<std::string, std::string> &valMap);
  void GetCoreInfo(std::map<std::string, std::string> &valMap);
  void GetCpuInfo(std::map<std::string, std::string> &valMap);
  void GetTop(std::map<std::string, std::string> &valMap);
  void GetDirInfo(std::map<std::string, std::string> &valMap);
  void GetMemInfo(std::map<std::string, std::string> &valMap);
  void GetCpuUsedInfo(std::map<std::string, std::string> &valMap);
  void GetNetcardInfo(std::map<std::string, std::string> &valMap);
  void GetNetcardUsedInfo(std::map<std::string, std::string> &valMap);

  std::string IntStr2FloatStr(std::string intStr, float fConversion, int iType);
  void Parse_Cpu(std::string strTmp,
                 std::map<std::string, std::string> &valMap);
  void Parse_Mem(std::string strTmp, float fConversion,
                 std::map<std::string, std::string> &valMap);
  void Parse_Swap(std::string strTmp, float fConversion,
                  std::map<std::string, std::string> &valMap);

 private:
  std::map<std::string,
           std::shared_ptr<SpotCmdInfoRef>>
      spotInfoMap;  //测点命令参数Map
  std::map<std::string, std::string> netcardMap;
  std::vector<std::string> dirVec;
  std::string systemDFInfoFile;
  std::string systemTopInfoFile;
  std::string boardId;  // board编号

  std::thread trapThread;   //线程句柄
  uint32_t limit_interval;  //扫描间隔
  bool bQuit;
};

#endif  // LOCALOSBOARD_H
