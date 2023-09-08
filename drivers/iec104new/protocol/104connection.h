#pragma once

#include <memory>
#include <mutex>
#include <queue>
#include <thread>

#include "104asdu.h"
#include "base/transfer.h"
#include "board.h"
#include "safeSocket.h"

struct SentASDU {
  uint64_t sentTime; /* required for T1 timeout */
  int seqNo;         /* data */
};

enum CS104_ConState {
  STATE_IDLE = 0,      //连接未使用状态（无tcp连接）
  STATE_INACTIVE = 1,  //
  STATE_ACTIVE = 2,
  STATE_WAITING_FOR_STARTDT_CON = 3,
  STATE_WAITING_FOR_STOPDT_CON = 4
};

extern struct CS104_APCIParameters defaultAPCIParameters;
extern struct CS101_AppLayerParameters defaultAppLayerParameters;

class IEC104Model {
 public:
  int addr;

 private:
  /* data */
  std::string hostname;
  int tcpPort;
  std::string transferParam;

  std::vector<uint8_t> recvBuffer;
  int recvBufPos;  //接收标位
  uint8_t sMessage[6];

  std::queue<SentASDU> sentASDUs;  // K-buffer
  int connectTimeoutInMs;          //连接超时，t0
  int maxSentASDUs;                /* 在尚未得到对方确认前提下，本站最多可以连续发送的I帧报文个数 - parameter k */
  int oldestSentASDU;              /* index of oldest entry in k-buffer */
  int newestSentASDU;              /* index of newest entry in k-buffer */

  int receiveCount;  //本站已接受的I格式报文个数
  int sendCount;     //本站已发送的I格式报文个数

  int unconfirmedReceivedIMessages;  //本站已接受还未向对方确认的I格式报文个数
  int unconfirmedSentIMessages;      //本站已发送还未向对方确认的I格式报文个数

  bool timeoutT2Trigger;          // t2触发器
  uint64_t lastConfirmationTime;  //最后确认时间
  uint64_t nextT3Timeout;         // T3超时时间
  uint64_t uMessageTimeout;       // U帧超时
  int sentTestFrames;             //发送的未受到返回的测试帧数

  //   运行状态;
  std::mutex mutexConState;
  CS104_ConState conState;
  bool running;
  bool failure;
  bool close;

  SafeSocket safeSocket;

  std::weak_ptr<Board> mboard;
  std::shared_ptr<CS104_APCIParameters> parameters;
  std::shared_ptr<CS101_AppLayerParameters> appLayerParamters;

 public:
  IEC104Model(std::shared_ptr<Board> board, const std::string& host, int tcpPort, int addr,
              std::shared_ptr<CS104_APCIParameters> parameters, std::shared_ptr<CS101_AppLayerParameters> appLayerParameters);
  IEC104Model();

  /*连接和超时相关函数*/

  void resetConnection();
  void connectionStart();
  void connectionClose();
  void connectionListen();
  void connectionCheck();

  void resetT3Timeout();
  bool checkSequenceNumber(int seqNumber);
  bool isSentBufferFull();
  void setAPCIParameters(std::shared_ptr<CS104_APCIParameters> parameters);
  void setAppLayerParameters(std::shared_ptr<CS101_AppLayerParameters> parameters);
  void setConnectTimeout(int millies);
  std::shared_ptr<CS104_APCIParameters> getAPCIParameters();
  bool handleTimeouts();
  bool isRunning();
  bool isFailure();
  bool isClose();
  Socket getSocket();

  /*收发报文*/
  int writeToConnect(uint8_t* buffer, int size);
  int receiveMessage();
  bool checkConfirmTimeout(uint64_t currentTime);
  void sendStartDT();
  void sendStopDT();

  //确认报文
  void confirmOutstandingMessages();
  bool checkMessage(uint8_t* buffer, int size);

  /*S帧*/
  void prepareSMessage(uint8_t* msg);
  void sendSMessage();
  /*I帧*/
  bool prepareIMessage(std::vector<uint8_t>& sendbuf, int sendCount, int receiveCount);

  int sendIMessage(std::vector<uint8_t>& sendbuf);

  void sendIMessageAndUpdateSentASDUs(std::vector<uint8_t>& sendbuf);

  bool sendASDUInternal(IEC104frame& frame);

  //总召唤命令
  bool sendInterrogationCommand(CS101_CauseOfTransmission cot, int ca, QualifierOfInterrogation qoi);

  //电能脉冲召唤命令
  bool sendCounterInterrogationCommand(CS101_CauseOfTransmission cot, int ca, uint8_t qcc);

  //控制通用命令
  bool sendProcessCommandEx(CS101_CauseOfTransmission cot, int ca, std::shared_ptr<InformationObject> sc);

  //单点读
  bool sendReadCommand(int ca, int ioa);

  //时钟同步命令
  bool sendClockSyncCommand(int ca, sCP56Time2a& newTime);

  //测试命令(弃用)
  bool sendTestCommand(int ca);

  //带CP56Time2a时标的测试命令,tsc:测试顺序号，控制站可以选择为任意值，响应的tsc必须与请求的相匹配
  bool sendTestCommandWithTimestamp(int ca, uint16_t tsc, sCP56Time2a& timestamp);

  static int64_t getTimeMsNow();

  int control(const std::string& spot_id, const std::variant<int64_t, double, std::string>& value);

  //解析I帧
  bool pushVaule(std::shared_ptr<IEC104ASDU> asdu);

  void translateQuality(const uint8_t& originQuality, XbrotherValueQuality& quality, XbrotherValueLable& lable);

  //根据写测点构建命令InformationObject
  std::shared_ptr<InformationObject> creatCommandBySpot(std::shared_ptr<Spot> spot, const std::variant<int64_t, double, std::string>& value);

  ~IEC104Model();
};

static uint8_t STARTDT_ACT_MSG[] = {0x68, 0x04, 0x07, 0x00, 0x00, 0x00};
#define STARTDT_ACT_MSG_SIZE 6

static uint8_t TESTFR_ACT_MSG[] = {0x68, 0x04, 0x43, 0x00, 0x00, 0x00};
#define TESTFR_ACT_MSG_SIZE 6

static uint8_t TESTFR_CON_MSG[] = {0x68, 0x04, 0x83, 0x00, 0x00, 0x00};
#define TESTFR_CON_MSG_SIZE 6

static uint8_t STOPDT_ACT_MSG[] = {0x68, 0x04, 0x13, 0x00, 0x00, 0x00};
#define STOPDT_ACT_MSG_SIZE 6

static uint8_t STARTDT_CON_MSG[] = {0x68, 0x04, 0x0b, 0x00, 0x00, 0x00};
#define STARTDT_CON_MSG_SIZE 6
