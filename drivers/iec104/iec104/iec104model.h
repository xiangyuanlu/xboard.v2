#ifndef IEC104_IEC104MODEL_H
#define IEC104_IEC104MODEL_H
#include <base/transfer.h>

#include <chrono>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
//#include "pkg/iotransfer/tcp/tcp_transfer.h"
//#include "protocol/iec104_command.h"

using xbrother::transfer::ITransfer;

enum CallProcess { enUnStart = 0, enStart = 1, enDoing = 2 };
enum RequestType {
  UStart = 0,                 // U帧start
  IAllCallStart = 1,          // I帧 总召唤开始1
  IAllCallStartElectric = 2,  // I帧电度总召唤
  UTest = 3,                  // U帧test，
  SInfoACK = 4,               // S帧确认
};
enum FrameType {
  enNoDefine = 0,  // U帧
  enUFrame = 1,    // U帧
  enIFrame = 2,    // I帧
  enSFrame = 3     // S帧
};
enum UFrameType {
  enU_Other = 0,
  enU_Start,     // U帧--开始
  enU_StartAck,  // U帧--开始确认
  enU_Stop,      // U帧--停止
  enU_StopAck,   // U帧--停止确认
  enU_Test,      // U帧--测试
  enU_TestAck    // U帧--测试确认
};
enum IFrameType {
  enI_AllCall,          // I帧--总召唤
  enI_AllCallAck,       // I帧--总召唤确认
  enI_AllCallEnd,       // I帧--总召唤结束
  enI_ElectricCall,     // I帧--电度召唤
  enI_ElectricCallAck,  // I帧-电度总召唤确认
  enI_ElectricCallEnd   // I帧-电度总召唤结束
};

struct Iec104CommandInfo {
  RequestType reqType;
  uint nextExecTime;     //下一次执行时间间隔
  std::time_t execTime;  //下一次执行时间
};

struct SpotCmdInfoRef {
  uint id;
  std::string cmdInfo;
  std::string resource_id;
};

class IEC104model {
 public:
  ushort iConfig_Addr;                   //设备地址
  uint32_t iConfig_ACKCount;             //接收I帧发送确认
  uint32_t iConfig_NoResponseReconnect;  //连续无返回次数后重联
  std::vector<std::shared_ptr<Iec104CommandInfo>> cmdInfosVec;

  // 模型构建
  IEC104model();
  ~IEC104model();

  void AddSpotCmdInfo(uint spotId, std::string resource_id,
                      std::string cmdInfo);
  int InitParam(std::string connParams, std::string boardID,
                uint32_t limitInterval);
  void SetQuit(bool bFlag);
  bool NeedQuit() { return bQuit; };
  void DoWork();
  void UnInit();

 private:
  std::mutex mu;
  bool bQuit;
  ITransfer* transfer_;          // TCP连接句柄
  std::string connString;        // 完整连接字符串参数
  std::string connIP;            // 104服务器IP
  std::string connPort;          // 104服务器PORT
  std::string board_id_;         // board编号
  bool isIec104Started;          // 104服务开启状态
  uint32_t limit_interval;       //扫描间隔
  CallProcess enAllCall;         //总召唤进行情况
  CallProcess enElectricCall;    //电度召唤进行情况
  ushort nSendSeq;               //发送序列号
  ushort nRecvSeq;               //接收序列号
  uint recvCount;                //接收I帧次数
  uint nNoResponseCount;         //没有接收到数据次数
  std::vector<uint8_t> sendBuf;  //发送命令包
  std::vector<uint8_t> recvBuf;  //接收命令包
  std::map<std::string, std::shared_ptr<SpotCmdInfoRef>>
      spotInfoMap;  //测点命令参数Map

  FrameType GetFrameType();
  UFrameType GetUFrameType();

  void SetValToSpotValueManager(
      std::map<std::string, std::string>
          spotValiMap);  //存储数据到框架测点区SpotValueManager

  bool IsConnect();                           //判断104连接状态
  int Connect();                              //连接104服务器
  void DisConnect();                          //断开连接
  bool NextExec();                            //执行业务
  void UpdateRecvSeq();                       //更新接收索引
  int SendData();                             //发送数据
  int RecvData();                             //接收数据
  int unpack();                               //命令解包
  void pack(RequestType reqType);             //命令组包
  bool CanExecCommand(RequestType reqType);   //是否可以执行此命令
  bool SetNextExecTime(RequestType reqType);  //设置下次执行时间
  int LinkStart();                            //开启链路
  int infoACK();                              // S帧数据确认
  int allCallStart();                         // I帧总召唤
  int allCallStartElectric();                 // I帧电度总召唤
  int UTest();                                // U帧测试

  int allCallAnalog();   // 总召遥测信号
  int allCallDigit();    // 总召遥信信号
  int analogElectric();  // 电度召唤
  int analogDial();
  int analogSOE();
};

#endif  // IEC104_IEC104MODEL_H
