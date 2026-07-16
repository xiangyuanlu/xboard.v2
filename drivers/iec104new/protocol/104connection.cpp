
#include "104connection.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>
#include <config/collect_config.h>
#include <spdlog/fmt/fmt.h>

#include <iostream>

#include "cstring"
#include "iec104_board.h"
#include "iec104_command_builder.h"
#include "iec104_command_log.h"
#include "pkg/util/log/log.h"
#include "spot_value_manager.h"
struct CS104_APCIParameters defaultAPCIParameters = {
    /* .k = */ 12,
    /* .w = */ 8,
    /* .t0 = */ 10,
    /* .t1 = */ 15,
    /* .t2 = */ 10,
    /* .t3 = */ 20};

struct CS101_AppLayerParameters defaultAppLayerParameters = {
    /* sizeOfTypeId =  */ 1,
    /* sizeOfVSQ = */ 1,
    /* sizeOfCOT = */ 2,
    /* originatorAddress = */ 0,
    /* sizeOfCA = */ 2,
    /* sizeOfIOA = */ 3,
    /*maxSizeOfASDU = */ 249};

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

IEC104Model::IEC104Model(std::shared_ptr<Board> board, const std::string& host, int tcpPort, int addr,
                         std::shared_ptr<CS104_APCIParameters> parameters, std::shared_ptr<CS101_AppLayerParameters> appLayerParameters) {
  mboard = board;
  // ip参数
  hostname = host;
  this->tcpPort = tcpPort;
  this->addr = addr;

  for (int i = 0; i < 6; i++)
    sMessage[i] = 0;
  recvBufPos = 0;
  recvBuffer.resize(256);

  this->parameters = parameters;
  this->appLayerParamters = appLayerParameters;
  connectTimeoutInMs = parameters->t0 * 1000;
  maxSentASDUs = parameters->k;
  oldestSentASDU = -1;
  newestSentASDU = -1;

  sendCount = 0;
  receiveCount = 0;

  unconfirmedReceivedIMessages = 0;
  unconfirmedSentIMessages = 0;

  timeoutT2Trigger = false;
  lastConfirmationTime = 0xffffffffffffffff;
  nextT3Timeout = 0;
  uMessageTimeout = 0;
  sentTestFrames = 0;

  running = false;
  failure = false;
  close = false;

  conState = STATE_IDLE;

  prepareSMessage(sMessage);
}

IEC104Model::IEC104Model() {
  // ip参数
  hostname = "";
  this->tcpPort = 2404;
  addr = 1;

  for (int i = 0; i < 6; i++)
    sMessage[i] = 0;
  recvBufPos = 0;
  recvBuffer.resize(256);

  this->parameters = std::make_shared<CS104_APCIParameters>(defaultAPCIParameters);
  this->appLayerParamters = std::make_shared<CS101_AppLayerParameters>(defaultAppLayerParameters);
  connectTimeoutInMs = parameters->t0 * 1000;
  maxSentASDUs = parameters->k;
  oldestSentASDU = -1;
  newestSentASDU = -1;

  sendCount = 0;
  receiveCount = 0;

  unconfirmedReceivedIMessages = 0;
  unconfirmedSentIMessages = 0;

  timeoutT2Trigger = false;
  lastConfirmationTime = 0xffffffffffffffff;
  nextT3Timeout = 0;
  uMessageTimeout = 0;
  sentTestFrames = 0;

  running = false;
  failure = false;
  close = false;

  conState = STATE_IDLE;

  prepareSMessage(sMessage);
}

void IEC104Model::resetT3Timeout() {
  nextT3Timeout = getTimeMsNow() + (parameters->t3 * 1000);
}

void IEC104Model::resetConnection() {
  connectTimeoutInMs = parameters->t0 * 1000;
  recvBufPos = 0;

  running = false;
  failure = false;
  close = false;

  receiveCount = 0;
  sendCount = 0;

  unconfirmedReceivedIMessages = 0;
  lastConfirmationTime = 0xffffffffffffffff;
  timeoutT2Trigger = false;

  oldestSentASDU = -1;
  newestSentASDU = -1;

  if (!sentASDUs.empty()) {
    std::queue<SentASDU> emptyQueue;
    std::swap(sentASDUs, emptyQueue);
  }
  maxSentASDUs = parameters->k;

  sentTestFrames = 0;
  uMessageTimeout = 0;

  conState = STATE_IDLE;

  resetT3Timeout();
}

//检查接收到的报文的接受序号是否有效并更新
bool IEC104Model::checkSequenceNumber(int seqNumber) {
  bool seqNoIsValid = false;  //序号是否有效
  int oldestValidSeqNo = -1;

  //已发报文队列为空
  if (sentASDUs.empty()) {
    if (seqNumber == sendCount)
      seqNoIsValid = true;
  } else {
    if (sentASDUs.front().seqNo <= sendCount) {
      if (seqNumber >= sentASDUs.front().seqNo && seqNumber <= sendCount)
        seqNoIsValid = true;
    } else {
      if (seqNumber >= sentASDUs.front().seqNo || seqNumber <= sendCount)
        seqNoIsValid = true;
    }
  }
  if (sentASDUs.front().seqNo == 0)
    oldestValidSeqNo = 32767;
  else
    oldestValidSeqNo = (sentASDUs.front().seqNo - 1) % 32768;
  if (oldestValidSeqNo == seqNumber)
    seqNoIsValid = true;

  //找到对应的已发序号，取消之前的t1
  if (seqNoIsValid) {
    while (!sentASDUs.empty()) {
      if (sentASDUs.front().seqNo > seqNumber)
        break;
      else
        sentASDUs.pop();
    }
  }
  return seqNoIsValid;
}

bool IEC104Model::isSentBufferFull() {
  if (sentASDUs.size() >= (uint)maxSentASDUs)
    return true;
  Debug("board {} sentBuffer is full", mboard.lock()->board_info_->resource_id);
  return false;
}

void IEC104Model::connectionStart() {
  {
    std::lock_guard<std::mutex> guard(mutexConState);
    running = false;
    failure = false;
    close = false;
  }
  //重置数据
  resetConnection();
  //建立连接
  safeSocket.creatSocket();
  if (safeSocket.get() != nullptr) {
    Socket_setConnectTimeout(safeSocket.get(), parameters->t0 * 1000);
  }
  if (Socket_connect(safeSocket.get(), hostname.c_str(), tcpPort)) {
    std::lock_guard<std::mutex> guard(mutexConState);
    running = true;
    conState = CS104_ConState::STATE_INACTIVE;
  } else {
    std::lock_guard<std::mutex> guard(mutexConState);
    failure = true;
    std::cout << "connect failed" << std::endl;
  }
  //如果连接成功，则会自动被纳入reator接收线程等待消息
}

void IEC104Model::connectionClose() {
  std::lock_guard<std::mutex> guard(mutexConState);
  close = true;
}

//被reactor线程调用，仅当检测到数据传输时调用
void IEC104Model::connectionListen() {
  int recv = receiveMessage();

  if (recv < 0) {
    std::lock_guard<std::mutex> guard(mutexConState);
    failure = true;
    std::cout << "recieve error" << std::endl;
  }

  if (recv > 0) {
    //校验收到的报文
    {
      std::lock_guard<std::mutex> guard(mutexConState);

      if (checkMessage(recvBuffer.data(), recv) == false) {
        failure = true;
        std::cout << "check message error" << std::endl;
      }
    }
  }

  {
    //检查接收的未确认个数是否超限，状态是否在等待关闭
    std::lock_guard<std::mutex> guard(mutexConState);
    if (unconfirmedReceivedIMessages >= parameters->w || conState == STATE_WAITING_FOR_STOPDT_CON) {
      confirmOutstandingMessages();
    }
  }
}

void IEC104Model::connectionCheck() {
  //检查是否超时或主动被关闭
  if (!handleTimeouts() || isClose() || isFailure()) {
    std::lock_guard<std::mutex> guard(mutexConState);
    //在关闭连接前把收到的所有未确认的报文确认掉
    if (unconfirmedReceivedIMessages > 0) {
      confirmOutstandingMessages();
    }
    conState = CS104_ConState::STATE_IDLE;
    running = false;
    failure = true;
    std::cout << "running is false" << std::endl;
    //连接关闭回收socket
    safeSocket.close();
  }
}

void IEC104Model::setAPCIParameters(std::shared_ptr<CS104_APCIParameters> parameters) {
  this->parameters = parameters;
  connectTimeoutInMs = parameters->t0 * 1000;
}

void IEC104Model::setAppLayerParameters(std::shared_ptr<CS101_AppLayerParameters> parameters) {
  this->appLayerParamters = parameters;
}

void IEC104Model::setConnectTimeout(int millies) {
  connectTimeoutInMs = millies;
}

std::shared_ptr<CS104_APCIParameters> IEC104Model::getAPCIParameters() {
  return parameters;
}

int IEC104Model::writeToConnect(uint8_t* buffer, int size) {
  // printf("sendBuf: ");
  // int i;
  // for (i = 0; i < size; i++) {
  //   printf("%02x ", buffer[i]);
  // }
  // printf("\n");
  if (conState == STATE_ACTIVE || conState == STATE_WAITING_FOR_STARTDT_CON || conState == STATE_WAITING_FOR_STOPDT_CON) {
    auto temBoard = mboard.lock();
    auto iec104Board = std::dynamic_pointer_cast<IEC104Board>(temBoard);
    if (iec104Board != nullptr) {
      auto commandLog = std::make_shared<IEC104CommandLog>();
      commandLog->logRequest(buffer, size);
      iec104Board->addDebugLog(commandLog);
    }
  }
  return Socket_write(safeSocket.get(), buffer, size);
}

//-1:错误报文, 0：报文不完整, >1完整报文的长度
int IEC104Model::receiveMessage() {
  int bufPos = recvBufPos;
  //读报文头
  if (bufPos == 0) {
    int readFirst = Socket_read(safeSocket.get(), recvBuffer.data(), 1);

    if (readFirst < 1)
      return readFirst;

    if (recvBuffer[0] != 0x68)
      return -1; /* message error */
    bufPos++;
  }

  //获取报文长度
  if (bufPos == 1) {
    int readCnt = Socket_read(safeSocket.get(), &recvBuffer[1], 1);

    if (readCnt < 0) {
      recvBufPos = 0;
      return -1;
    }
    //没读到，报文不完整
    else if (readCnt == 0) {
      recvBufPos = 1;
      return 0;
    }

    bufPos++;
  }

  //读取APDU内容
  if (bufPos > 1) {
    int length = recvBuffer[1];

    int remainingLength = length - bufPos + 2;

    int readCnt = Socket_read(safeSocket.get(), &recvBuffer[bufPos], remainingLength);

    //正好读完
    if (readCnt == remainingLength) {
      //下一次从头开始读
      recvBufPos = 0;
      return length + 2;
    } else if (readCnt == -1) {
      recvBufPos = 0;
      return -1;
    } else {
      //没读完
      recvBufPos = bufPos + readCnt;
      return 0;
    }
  }

  recvBufPos = bufPos;
  return 0;
}

bool IEC104Model::checkConfirmTimeout(uint64_t currentTime) {
  if (currentTime > lastConfirmationTime) {
    if (currentTime - lastConfirmationTime > (uint)parameters->t2 * 1000) {
      return true;
    }
  }
  return false;
}

void IEC104Model::confirmOutstandingMessages() {
  std::cout << "send S message, " << unconfirmedReceivedIMessages << std::endl;
  lastConfirmationTime = getTimeMsNow();
  unconfirmedReceivedIMessages = 0;
  timeoutT2Trigger = false;
  sendSMessage();
}

bool IEC104Model::checkMessage(uint8_t* buffer, int size) {
  bool retVal = true;

  //若控制域第一个和第三个8位组第一个bit为1则是I帧
  if ((buffer[2] & 1) == 0) {
    if (timeoutT2Trigger == false) {
      timeoutT2Trigger = true;
      lastConfirmationTime = getTimeMsNow(); /* start timeout T2 */
    }

    if (size < 7) {
      printf("I msg too small!\n");
      retVal = false;
      return false;
    }
    //获取发送和接受序号
    int frameSendSequenceNumber = ((buffer[3] * 0x100) + (buffer[2] & 0xfe)) / 2;
    int frameRecvSequenceNumber = ((buffer[5] * 0x100) + (buffer[4] & 0xfe)) / 2;

    printf("Received I frame: N(S) = %i N(R) = %i\n", frameSendSequenceNumber, frameRecvSequenceNumber);

    // int i;
    // printf("Received: ");
    // for (i = 0; i < size; i++) {
    //   printf("%02x ", buffer[i]);
    // }
    // printf("\n");

    //检查对方的发送序号是否有效
    if (frameSendSequenceNumber != receiveCount) {
      printf("Sequence error: Close connection!");

      retVal = false;

      return retVal;
    }

    //检查被控站的接收序号
    if (checkSequenceNumber(frameRecvSequenceNumber) == false) {
      Error("board {} check message error", mboard.lock()->board_info_->resource_id);
      retVal = false;

      return retVal;
    }

    receiveCount = (receiveCount + 1) % 32768;  //以2^15为模
    unconfirmedReceivedIMessages++;

    //收到的正确I帧转为ASDU，解出测点
    auto asdu = IEC104ASDU::creatFromBuffer(appLayerParamters, buffer + 6, size - 6);

    if (asdu != nullptr) {
      pushVaule(asdu);
    } else {
      retVal = false;
      return retVal;
    }
  }
  //判断是否是U帧
  else if ((buffer[2] & 0x03) == 0x03) {
    printf("Received U frame\n");

    uMessageTimeout = 0;

    //如果是测试报文
    if (buffer[2] == 0x43) {
      printf("Send TESTFR_CON\n");

      writeToConnect(TESTFR_CON_MSG, TESTFR_CON_MSG_SIZE);
    } else if (buffer[2] == 0x83) { /* TESTFR_CON */
      printf("Rcvd TESTFR_CON\n");
      sentTestFrames = 0;
    } else if (buffer[2] == 0x07) { /* STARTDT_ACT */
      printf("Send STARTDT_CON\n");

      writeToConnect(STARTDT_CON_MSG, STARTDT_CON_MSG_SIZE);

      conState = STATE_ACTIVE;
    } else if (buffer[2] == 0x0b) { /* STARTDT_CON */
      printf("Received STARTDT_CON\n");

      conState = STATE_ACTIVE;
    } else if (buffer[2] == 0x23) { /* STOPDT_CON */
      printf("Received STOPDT_CON\n");

      conState = STATE_INACTIVE;
    }

    if (conState == STATE_ACTIVE) {
      auto temBoard = mboard.lock();
      auto iec104Board = std::dynamic_pointer_cast<IEC104Board>(temBoard);
      if (iec104Board != nullptr) {
        auto commandLog = std::make_shared<IEC104CommandLog>();
        commandLog->logResponse(buffer, size);
        iec104Board->addDebugLog(commandLog);
      }
    }

  } else if (buffer[2] == 0x01) { /* S-message */
    {
      if (conState == STATE_ACTIVE) {
        auto temBoard = mboard.lock();
        auto iec104Board = std::dynamic_pointer_cast<IEC104Board>(temBoard);
        if (iec104Board != nullptr) {
          auto commandLog = std::make_shared<IEC104CommandLog>();
          commandLog->logResponse(buffer, size);
          iec104Board->addDebugLog(commandLog);
        }
      }
    }
    int seqNo = (buffer[4] + buffer[5] * 0x100) / 2;

    printf("Rcvd S(%i) (own sendcounter = %i)\n", seqNo, sendCount);

    if (checkSequenceNumber(seqNo) == false) {
      retVal = false;

      return retVal;
    }
  }

  resetT3Timeout();
  return retVal;
}

bool IEC104Model::handleTimeouts() {
  bool retVal = true;

  uint64_t currentTime = getTimeMsNow();

  if (currentTime > nextT3Timeout) {
    if (sentTestFrames > 2) {
      printf("Timeout for TESTFR_CON message\n");

      //关闭连接
      retVal = false;
      return retVal;
    } else {
      printf("U message T3 timeout\n");

      writeToConnect(TESTFR_ACT_MSG, TESTFR_ACT_MSG_SIZE);

      uMessageTimeout = currentTime + (parameters->t1 * 1000);
      sentTestFrames++;

      resetT3Timeout();
    }
  }

  //检测t2是否超时
  if (unconfirmedReceivedIMessages > 0) {
    if (checkConfirmTimeout(currentTime)) {
      confirmOutstandingMessages();
    }
  }
  //检查U帧t1是否超时
  if (uMessageTimeout != 0) {
    if (currentTime > uMessageTimeout) {
      printf("U message T1 timeout\n");
      retVal = false;
      return retVal;
    }
  }

  //检查I帧t1是否超时
  if (!sentASDUs.empty()) {
    if (currentTime > sentASDUs.front().sentTime) {
      if ((currentTime - sentASDUs.front().sentTime) >= (uint64_t)(parameters->t1 * 1000)) {
        printf("I message timeout\n");
        retVal = false;
      }
    }
  }

  return retVal;
}

bool IEC104Model::isRunning() {
  bool isRunning;
  {
    std::lock_guard<std::mutex> guard(mutexConState);
    isRunning = running;
  }
  return isRunning;
}

bool IEC104Model::isFailure() {
  bool isFailure;
  {
    std::lock_guard<std::mutex> guard(mutexConState);
    isFailure = failure;
  }
  return isFailure;
}

bool IEC104Model::isClose() {
  bool isClose;
  {
    std::lock_guard<std::mutex> guard(mutexConState);
    isClose = close;
  }
  return isClose;
}

Socket IEC104Model::getSocket() {
  return safeSocket.get();
}

void IEC104Model::prepareSMessage(uint8_t* msg) {
  msg[0] = 0x68;
  msg[1] = 0x04;
  msg[2] = 0x01;
  msg[3] = 0x00;
}

void IEC104Model::sendStartDT() {
  std::lock_guard<std::mutex> guard(mutexConState);
  conState = STATE_WAITING_FOR_STARTDT_CON;

  writeToConnect(STARTDT_ACT_MSG, STARTDT_ACT_MSG_SIZE);
}

void IEC104Model::sendStopDT() {
  std::lock_guard<std::mutex> guard(mutexConState);
  //停止之前先确认受到的所有报文
  confirmOutstandingMessages();

  conState = STATE_WAITING_FOR_STOPDT_CON;

  writeToConnect(STOPDT_ACT_MSG, STOPDT_ACT_MSG_SIZE);
}

void IEC104Model::sendSMessage() {
  uint8_t* msg = sMessage;

  msg[4] = (uint8_t)((receiveCount % 128) * 2);
  msg[5] = (uint8_t)(receiveCount / 128);

  writeToConnect(msg, 6);
}

bool IEC104Model::prepareIMessage(std::vector<uint8_t>& sendbuf, int sendCount, int receiveCount) {
  if (sendbuf.size() < 6) {
    return false;
  }
  sendbuf[0] = 0X68;
  sendbuf[1] = (uint8_t)(sendbuf.size() - 2);

  sendbuf[2] = (uint8_t)((sendCount % 128) * 2);
  sendbuf[3] = (uint8_t)(sendCount / 128);

  sendbuf[4] = (uint8_t)((receiveCount % 128) * 2);
  sendbuf[5] = (uint8_t)(receiveCount / 128);
  return true;
}

int IEC104Model::sendIMessage(std::vector<uint8_t>& sendbuf) {
  prepareIMessage(sendbuf, sendCount, receiveCount);
  writeToConnect(sendbuf.data(), sendbuf.size());

  sendCount = (sendCount + 1) % 32768;

  unconfirmedReceivedIMessages = 0;
  timeoutT2Trigger = false;

  return sendCount;
}

void IEC104Model::sendIMessageAndUpdateSentASDUs(std::vector<uint8_t>& sendbuf) {
  SentASDU current;
  current.seqNo = sendIMessage(sendbuf);
  current.sentTime = getTimeMsNow();
  sentASDUs.emplace(current);
}

bool IEC104Model::sendASDUInternal(IEC104frame& frame) {
  bool retVal = false;
  std::vector sendbuf = frame.getBuffer();

  if (isRunning()) {
    {
      std::lock_guard<std::mutex> guard(mutexConState);
      if (isSentBufferFull() == false) {
        sendIMessageAndUpdateSentASDUs(sendbuf);
        retVal = true;
      }
    }
  }

  return retVal;
}

bool IEC104Model::sendInterrogationCommand(CS101_CauseOfTransmission cot, int ca, QualifierOfInterrogation qoi) {
  auto frame = IEC104frame();
  frame.init(*appLayerParamters, C_IC_NA_1, 1, cot, ca);
  frame.addIOA(*appLayerParamters, 0);
  //存入QOI，召唤限定词
  frame.setNextByte((uint8_t)qoi);

  return sendASDUInternal(frame);
}
bool IEC104Model::sendCounterInterrogationCommand(CS101_CauseOfTransmission cot, int ca, uint8_t qcc) {
  auto frame = IEC104frame();
  frame.init(*appLayerParamters, C_CI_NA_1, 1, cot, ca);
  frame.addIOA(*appLayerParamters, 0);
  //存入qcc，召唤限定词
  frame.setNextByte(qcc);

  return sendASDUInternal(frame);
}

bool IEC104Model::sendProcessCommandEx(CS101_CauseOfTransmission cot, int ca, std::shared_ptr<InformationObject> sc) {
  auto frame = IEC104frame();
  frame.init(*appLayerParamters, sc->type, 1 /*连续：false,个数： 1*/, cot, ca);
  sc->encode(frame, *appLayerParamters, false);
  return sendASDUInternal(frame);
}

bool IEC104Model::sendReadCommand(int ca, int ioa) {
  auto frame = IEC104frame();
  frame.init(*appLayerParamters, C_RD_NA_1, 1, CS101_COT_REQUEST, ca);

  frame.addIOA(*appLayerParamters, ioa);

  return sendASDUInternal(frame);
}

bool IEC104Model::sendClockSyncCommand(int ca, int64_t newTime) {
  auto frame = IEC104frame();
  std::vector<uint8_t> cp56;
  setCP56Time2aFromMsTimestamp(cp56, newTime);
  frame.init(*appLayerParamters, C_CS_NA_1, 1, CS101_COT_ACTIVATION, ca);

  frame.addIOA(*appLayerParamters, 0);
  frame.appendBytes(cp56.data(), 7);

  return sendASDUInternal(frame);
}

bool IEC104Model::sendTestCommand(int ca) {
  auto frame = IEC104frame();
  frame.init(*appLayerParamters, C_TS_NA_1, 1, CS101_COT_ACTIVATION, ca);

  frame.addIOA(*appLayerParamters, 0);
  frame.setNextByte(0xcc);
  frame.setNextByte(0x55);

  return sendASDUInternal(frame);
}

bool IEC104Model::sendTestCommandWithTimestamp(int ca, uint16_t tsc, sCP56Time2a& timestamp) {
  auto frame = IEC104frame();
  frame.init(*appLayerParamters, C_TS_TA_1, 1, CS101_COT_ACTIVATION, ca);

  // TODO 这里应该调用编码函数添加单个数据,暂时手动组装

  //设置数据地址，默认0
  frame.setNextByte(0);
  if (appLayerParamters->sizeOfIOA > 1)
    frame.setNextByte(0);
  if (appLayerParamters->sizeOfIOA > 2)
    frame.setNextByte(0);

  //设置tsc
  frame.setNextByte(tsc % 0x100);
  frame.setNextByte(tsc / 0x100);
  //设置数据
  frame.appendBytes(timestamp.encodedValue, 7);

  return sendASDUInternal(frame);
}

int64_t IEC104Model::getTimeMsNow() {
  auto tp = std::chrono::time_point_cast<std::chrono::milliseconds>(
      std::chrono::system_clock::now());
  auto tmp = std::chrono::duration_cast<std::chrono::milliseconds>(
      tp.time_since_epoch());
  return tmp.count();
}

int IEC104Model::control(const std::string& spot_id, const std::variant<int64_t, double, std::string>& value) {
  auto temBoard = mboard.lock();
  auto iec104Board = std::dynamic_pointer_cast<IEC104Board>(temBoard);
  if (iec104Board == nullptr) {
    Error("Board {} control failed,translate to IEC104Board failed", temBoard->board_info_->resource_id);
    return -1;
  }
  auto writeSpots = iec104Board->getWriteSpots();
  if (writeSpots.find(spot_id) != writeSpots.end()) {
    std::shared_ptr<InformationObject> io = creatCommandBySpot(writeSpots[spot_id], value);
    if (io == nullptr)
      return -1;
    if (sendProcessCommandEx(CS101_COT_ACTIVATION, addr, io)) {
      Info("board {} spot: {} control value :{} send success",
           temBoard->board_info_->resource_id, spot_id, std::get<2>(value));
      return SUCCESS_X;
    } else {
      Info("board {} spot: {} control value :{} error: send command failed",
           temBoard->board_info_->resource_id, spot_id, std::get<2>(value));
      return -1;
    }
  }

  //兼容传入的spotid为标准化id
  std::vector<std::string> vec = absl::StrSplit(spot_id, "_");
  if (vec.size() >= 5) {
    std::string standID = vec[2] + "_" + vec[3] + "_" + vec[4];
    for (auto& par : writeSpots) {
      if (par.second->standard_id == standID) {
        std::shared_ptr<InformationObject> io = creatCommandBySpot(par.second, value);
        if (io == nullptr)
          return -1;

        if (sendProcessCommandEx(CS101_COT_ACTIVATION, addr, io)) {
          Info("board {} spot: {} control value :{} send success",
               temBoard->board_info_->resource_id, spot_id, std::get<2>(value));
          return SUCCESS_X;
        } else {
          Info("board {} spot: {} control value :{} failed,send error",
               temBoard->board_info_->resource_id, spot_id, std::get<2>(value));
          return -1;
        }
      }
    }
  }
  //找不到对应的写测点，应检查点表格式
  Error("board {} spot: {} control value :{} failed ,can not find the writeSpot");
  return -1;
}

bool IEC104Model::pushVaule(std::shared_ptr<IEC104ASDU> asdu) {
  auto temBoard = mboard.lock();
  auto iec104Board = std::dynamic_pointer_cast<IEC104Board>(temBoard);
  if (iec104Board == nullptr) {
    return false;
  }
  auto commandLog = std::make_shared<IEC104CommandLog>();
  commandLog->logRequest(nullptr, 0);
  commandLog->logResponse(asdu->getAsdu().data(), asdu->getAsdu().size());

  //获取采集逻辑
  std::string ver;
  CollectConfig::Instance().ConfigGet("collect_rule", ver);
  //依次取出报文中的数据并推送
  int numOfValues = asdu->getNumberOfElements();
  std::vector<SpotValue> spotValues;
  for (int i = 0; i < numOfValues; i++) {
    auto io = asdu->getElement(i);
    if (io == nullptr)
      continue;
    auto& readSpots = iec104Board->getReadSpots();
    auto par = readSpots.find(io->addr);

    //没找到则下一位
    if (par == readSpots.end())
      continue;
    auto value = io->getValue();
    //品质和标签
    XbrotherValueQuality quality = XbrotherValueQuality::Invaild;
    XbrotherValueLable lable = XbrotherValueLable::NoLable;

    XbrotherStatus sts = XbrotherStatus::Normal;
    //解析测点
    if (par->second->spot_parser_->Parse(NULL, 0, value)) {
      std::lock_guard<std::mutex> lock(par->second->mtxVal_);
      par->second->lastValue_ = value;
      par->second->data_ms = io->getTimestampOfIO();
      translateQuality(io->getQuality(), quality, lable);
    } else {
      //解析失败，旧模式值为无效，新模式值为旧值
      std::lock_guard<std::mutex> lock(par->second->mtxVal_);
      quality = XbrotherValueQuality::Invaild;
      value = temBoard->break_off_value_;
      if (ver == "new") {
        //新采集逻辑显示最后采集到的值
        value = par->second->lastValue_;
        if (par->second->lastValue_ != temBoard->break_off_value_) {
          quality = XbrotherValueQuality::OldData;
        }
      }
      sts = XbrotherStatus::ErrorData;
    }
    std::string valTxt;
    switch (value.index()) {
      case 0:
        valTxt = std::to_string(std::get<0>(value));
        break;
      case 1:
        valTxt = fmt::format("{:.8G}", std::get<1>(value));
        break;
      case 2:
        valTxt = std::get<2>(value);
        break;
    }
    if (iec104Board->spotidToUnit_.find(par->second->id) != iec104Board->spotidToUnit_.end()) {
      SpotValueManager::Instance().SetResourceIdToUnit(par->second->resource_id, iec104Board->spotidToUnit_[par->second->id]);
    }
    spotValues.emplace_back(quality, par->second->spot_type, lable, io->getTimestampOfIO() / 1000, par->second->data_ms, getTimeMsNow(),
                            par->second->id, sts, par->second->resource_id, par->second->standard_id, valTxt);
    std::vector<std::string> args;
    args.push_back(par->second->name);
    args.push_back(par->second->resource_id);
    args.push_back("1");
    args.push_back(valTxt);
    args.push_back(std::to_string(par->second->id));
    commandLog->logSpot(args);
  }
  iec104Board->addDebugLog(commandLog);

  if (spotValues.size() > 0) {
    if (iec104Board != nullptr) {
      SpotValue brdVal;
      brdVal.resource_id = iec104Board->board_info_->resource_id;
      brdVal.status = XbrotherStatus::Normal;
      brdVal.value = std::to_string((int)brdVal.status);
      brdVal.timestamp = std::time(nullptr);
      SpotValueManager::Instance().AddValue(
          brdVal, spotValues, !iec104Board->status_.IsEnableValueRule());
    }
  }
  return true;
}

void IEC104Model::translateQuality(const uint8_t& originQuality, XbrotherValueQuality& quality, XbrotherValueLable& lable) {
  switch (originQuality) {
    case IEC60870_QUALITY_RESERVED:
    case IEC60870_QUALITY_GOOD:
      quality = XbrotherValueQuality::Good;
      break;
    case IEC60870_QUALITY_ELAPSED_TIME_INVALID:
    case IEC60870_QUALITY_INVALID:
    case IEC60870_QUALITY_NON_TOPICAL:
      quality = XbrotherValueQuality::Invaild;
      break;
    case IEC60870_QUALITY_OVERFLOW:
      quality = XbrotherValueQuality::OutOfRange;
      break;
    case IEC60870_QUALITY_SUBSTITUTED:
      lable = XbrotherValueLable::Substitute;
      break;
    case IEC60870_QUALITY_BLOCKED:
      lable = XbrotherValueLable::Blocked;
      break;
    default:
      quality = XbrotherValueQuality::Good;
      break;
  }
}

std::shared_ptr<InformationObject> IEC104Model::creatCommandBySpot(std::shared_ptr<Spot> spot, const std::variant<int64_t, double, std::string>& value) {
  auto iec104Spot = std::dynamic_pointer_cast<IEC104Spot>(spot);
  std::shared_ptr<InformationObject> io = nullptr;
  switch (iec104Spot->type) {
    case C_SC_NA_1: {
      bool paramValue;
      std::string valString = std::get<2>(value);
      if (absl::SimpleAtob(valString, &paramValue) == true) {
        io = std::make_shared<SingleCommand>(iec104Spot->ioa, paramValue, false, 0);
      }
    } break;
    case C_DC_NA_1: {
      int paramValue;
      std::string valString = std::get<2>(value);
      if (absl::SimpleAtoi(valString, &paramValue) == true) {
        io = std::make_shared<DoubleCommand>(iec104Spot->ioa, paramValue, false, 0);
      }

    } break;

    case C_SC_TA_1: {
      bool paramValue;
      std::string valString = std::get<2>(value);
      if (absl::SimpleAtob(valString, &paramValue) == true) {
        std::vector<uint8_t> cp56;
        setCP56Time2aFromMsTimestamp(cp56, IEC104Model::getTimeMsNow());
        io = std::make_shared<SingleCommandWithCP52Time2a>(iec104Spot->ioa, paramValue, false, 0, cp56);
      }
    } break;

    case C_DC_TA_1: {
      int paramValue;
      std::string valString = std::get<2>(value);
      if (absl::SimpleAtoi(valString, &paramValue) == true) {
        std::vector<uint8_t> cp56;
        setCP56Time2aFromMsTimestamp(cp56, IEC104Model::getTimeMsNow());
        io = std::make_shared<DoubleCommandWithCP52Time2a>(iec104Spot->ioa, paramValue, false, 0, cp56);
      }
    } break;

    case C_RC_NA_1: {
      int paramValue;
      std::string valString = std::get<2>(value);
      if (absl::SimpleAtoi(valString, &paramValue) == true) {
        io = std::make_shared<StepCommand>(iec104Spot->ioa, paramValue, false, 0);
      }

    } break;

    case C_RC_TA_1: {
      int paramValue;
      std::string valString = std::get<2>(value);
      if (absl::SimpleAtoi(valString, &paramValue) == true) {
        std::vector<uint8_t> cp56;
        setCP56Time2aFromMsTimestamp(cp56, IEC104Model::getTimeMsNow());
        io = std::make_shared<StepCommandWithCP52Time2a>(iec104Spot->ioa, paramValue, false, 0, cp56);
      }
    } break;

    case C_SE_NA_1: {
      float paramValue;
      std::string valString = std::get<2>(value);
      if (absl::SimpleAtof(valString, &paramValue) == true) {
        io = std::make_shared<SetpointCommandNormalized>(iec104Spot->ioa, paramValue, false, 0);
      }
    } break;

    case C_SE_NB_1: {
      int paramValue;
      std::string valString = std::get<2>(value);
      if (absl::SimpleAtoi(valString, &paramValue) == true) {
        io = std::make_shared<SetpointCommandScaled>(iec104Spot->ioa, paramValue, false, 0);
      }

    } break;

    case C_SE_NC_1: {
      float paramValue;
      std::string valString = std::get<2>(value);
      if (absl::SimpleAtof(valString, &paramValue) == true) {
        io = std::make_shared<SetpointCommandShort>(iec104Spot->ioa, paramValue, false, 0);
      }

    } break;

    case C_BO_NA_1: {
      uint32_t paramValue;
      std::string valString = std::get<2>(value);
      if (absl::SimpleAtoi(valString, &paramValue) == true) {
        io = std::make_shared<Bitstring32Command>(iec104Spot->ioa, paramValue);
      }

    } break;

    case C_SE_TA_1: {
      float paramValue;
      std::string valString = std::get<2>(value);
      if (absl::SimpleAtof(valString, &paramValue) == true) {
        std::vector<uint8_t> cp56;
        setCP56Time2aFromMsTimestamp(cp56, IEC104Model::getTimeMsNow());
        io = std::make_shared<SetpointCommandNormalizedWithCP56Time2a>(iec104Spot->ioa, paramValue, false, 0, cp56);
      }

    } break;

    case C_SE_TB_1: {
      int paramValue;
      std::string valString = std::get<2>(value);
      if (absl::SimpleAtoi(valString, &paramValue) == true) {
        std::vector<uint8_t> cp56;
        setCP56Time2aFromMsTimestamp(cp56, IEC104Model::getTimeMsNow());
        io = std::make_shared<SetpointCommandScaledWithCP56Time2a>(iec104Spot->ioa, paramValue, false, 0, cp56);
      }
    } break;

    case C_SE_TC_1: {
      float paramValue;
      std::string valString = std::get<2>(value);
      if (absl::SimpleAtof(valString, &paramValue) == true) {
        std::vector<uint8_t> cp56;
        setCP56Time2aFromMsTimestamp(cp56, IEC104Model::getTimeMsNow());

        io = std::make_shared<SetpointCommandShortWithCP56Time2a>(iec104Spot->ioa, paramValue, false, 0, cp56);
      }
    } break;

    case C_BO_TA_1: {
      uint32_t paramValue;
      std::string valString = std::get<2>(value);
      if (absl::SimpleAtoi(valString, &paramValue) == true) {
        std::vector<uint8_t> cp56;
        setCP56Time2aFromMsTimestamp(cp56, IEC104Model::getTimeMsNow());
        io = std::make_shared<Bitstring32CommandWithCP56Time2a>(iec104Spot->ioa, paramValue, cp56);
      }
    } break;

    default:
      break;
  }
  return io;
}

IEC104Model::~IEC104Model() {
}