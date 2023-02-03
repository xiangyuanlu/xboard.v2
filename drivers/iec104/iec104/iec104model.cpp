
#include "iec104model.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>

#include <iostream>
#include <string_view>

#include "CommonConvert.h"
#include "board.h"
#include "board_manager.h"
//#include "iec104_agent_builder.h"
//#include "iec104_command_builder.h"
#include "log/log.h"
#include "spot_value_manager.h"
#include "stdio.h"

// 模型相关
IEC104model::IEC104model() {
  transfer_ = nullptr;
  isIec104Started = false;
  enAllCall = CallProcess::enUnStart;
  enElectricCall = CallProcess::enUnStart;
  nSendSeq = 0;
  nRecvSeq = 0;
  nNoResponseCount = 0;
  iConfig_ACKCount = 8;
  iConfig_NoResponseReconnect = 120;
  bQuit = false;
  limit_interval = 1000;
}

IEC104model::~IEC104model() {}

int IEC104model::InitParam(std::string connParams, std::string boardID,
                           uint32_t limitInterval) {
  connString = connParams;
  board_id_ = boardID;
  limit_interval = limitInterval;

  std::map<std::string_view, std::string_view> params =
      absl::StrSplit(connString, absl::ByAnyChar(";="));

  connIP = std::string(params["ip"]);
  connPort = std::string(params["port"]);
  Info("{}:{} InitParam {}", connIP, connPort, connParams);

  return 0;
}

void IEC104model::SetQuit(bool bFlag) {
  std::lock_guard<std::mutex> lock(mu);
  bQuit = bFlag;
}

void IEC104model::AddSpotCmdInfo(uint spotId, std::string resource_id,
                                 std::string cmdInfo) {
  Debug("{}:{} spotId:{} cmdInfoStr:{} resource_id:{}", connIP, connPort,
        std::to_string(spotId), cmdInfo, resource_id);

  if (cmdInfo != "") {
    auto spotInfo = std::make_shared<SpotCmdInfoRef>();
    spotInfo->id = spotId;
    spotInfo->resource_id = resource_id;
    spotInfo->cmdInfo = cmdInfo;
    spotInfoMap[cmdInfo] = spotInfo;
  }
}

void IEC104model::UnInit() { DisConnect(); }

bool IEC104model::IsConnect() {
  if (transfer_ == nullptr) {
    return false;
  }

  return transfer_->IsConnected();
}

int IEC104model::Connect() {
  if (transfer_ == nullptr) {
    Error("{}:{} IEC104model::Connect transfer_ = null", connIP, connPort);
    //创建 Tranfer
    transfer_ = xbrother::transfer::CreateTransfer(connString.c_str());
    if (transfer_ == nullptr) {
      Error("{}:{} IEC104model::Connect transfer_ = null", connIP, connPort);

      return -1;
    }
  }

  return transfer_->Connect();
}

void IEC104model::DisConnect() {
  Error("{}:{} IEC104model::DisConnect ...", connIP, connPort);
  if (IsConnect()) {
    transfer_->Close();
  }
  xbrother::transfer::Destory(transfer_);
  transfer_ = nullptr;

  isIec104Started = false;
  enAllCall = CallProcess::enUnStart;
  enElectricCall = CallProcess::enUnStart;
}

void IEC104model::DoWork() {
  if (!IsConnect()) {
    isIec104Started = false;
    std::cout << "网络没有连接，开始连接..." << std::endl;
    Error("{}:{} not connect,start connect ...", connIP, connPort);
    if (Connect() != 0) {
      std::this_thread::sleep_for(std::chrono::milliseconds(5 * 1000));
      return;
    }
    Error("{}:{} connect ok ...", connIP, connPort);
    std::cout << "网络连接正常..." << std::endl;
  }

  if (!NextExec()) {
    Error("{}:{} send or recv error,disconnect ...", connIP, connPort);
    std::cout << "发生异常，断开网络连接..." << std::endl;
    DisConnect();
    std::this_thread::sleep_for(std::chrono::milliseconds(5 * 1000));
  }
}

bool IEC104model::NextExec() {
  //判断是否开启连接
  if (!isIec104Started) {
    if (LinkStart() != CommandStatus::kStatusOK) {
      return false;
    }
  } else {
    // if (CanExecCommand(RequestType::UStart)) {
    //   if (LinkStart() != CommandStatus::kStatusOK) {
    //     return false;
    //   }
    // }
    if (CanExecCommand(RequestType::IAllCallStart) && enAllCall == enUnStart &&
        enElectricCall == enUnStart) {
      //定时1min召唤,且没有电度召唤
      Info("{}:{} allCallStart start ...", connIP, connPort);
      std::cout << "定时总召唤开始..." << std::endl;
      allCallStart();
      enAllCall = enStart;
    }
    if (CanExecCommand(RequestType::IAllCallStartElectric) &&
        enAllCall == enUnStart && enElectricCall == enUnStart) {
      //定时1min召唤,且没有总召唤
      Info("{}:{} allCallStartElectric start ...", connIP, connPort);
      std::cout << "电度召唤开始..." << std::endl;
      allCallStartElectric();
      enElectricCall = enStart;
    }
    if (nNoResponseCount > 10 && enAllCall == enUnStart &&
        enElectricCall == enUnStart) {
      UTest();
    }
  }

  int nRet = RecvData();
  if (nRet != CommandStatus::kStatusOK) {
    if (nRet == CommandStatus::kStatusNoResponse) {
      nNoResponseCount++;
      if (nNoResponseCount < iConfig_NoResponseReconnect) {
        return true;
      }
    }

    return false;
  }

  nNoResponseCount = 0;
  FrameType frameType = GetFrameType();

  if (frameType == enUFrame) {  // U帧

    UFrameType uFrameType = GetUFrameType();
    if (uFrameType == enU_StartAck) {  //启动确认
      Info("{}:{} UFrame link IEC104 server confirm ok!", connIP, connPort);
      isIec104Started = true;
    } else if (uFrameType == enU_TestAck) {  // U帧 测试连接确认
      Debug("{}:{} UFrame Test confirm ok!", connIP, connPort);
      // m_ntestCount--;
    }
  } else if (frameType == enSFrame) {  // S帧数据确认
    if (recvBuf[1] == 0x04 && recvBuf[2] == 0x01 && recvBuf[3] == 0x00 &&
        recvBuf[4] == 0x02 && recvBuf[5] == 0x00) {
      Info("{}:{} SFrame data confirm", connIP, connPort);

      if (infoACK() != CommandStatus::kStatusOK) {
        return false;
      }
    }
  } else if (frameType == enIFrame) {  // I帧
    UpdateRecvSeq();
    Debug("{}:{} IFrame:{}", connIP, connPort, std::to_string(recvBuf[6]));
    switch (recvBuf[6]) {
        // 			case 0x09: //
        // 遥测：两个字节数据值（短整型），一个字节质量位，负数用补码表示。
        // 				myTraceLog->XLOG(LOG_DEBUG2, m_equipNo,
        // "I帧
        // 遥测：两个字节数据值（短整型），一个字节质量位，负数用补码表示。");
        // 				if (m_buffData[8] == 0x14 ||
        // m_buffData[8]
        // == 0x03 || m_buffData[8] == 0x01) {
        // analogDial(buftmp);
        // 				}
        // 				break;
      case 0x0B:  // 遥测：带3个字节时标的不带时标的标度化值，每个遥测值占6个字节
        Debug("{}:{} IFrame YC 0x0B", connIP, connPort);
        if (recvBuf[8] == 0x14 || recvBuf[8] == 0x03 || recvBuf[8] == 0x01) {
          analogDial();
        }
        break;
      case 0x0D:  // 遥测：带品质描述的浮点值，每个遥测值占5个字节
        Debug("{}:{} IFrame YC 0x0D", connIP, connPort);
        if (recvBuf[8] == 0x14) {
          allCallAnalog();
        }  //突变、周期、循环
        else if (recvBuf[8] == 0x03 || recvBuf[8] == 0x01) {
          allCallAnalog();
        }
        break;
      case 0x15:  // 遥测：不带品质描述的测量值，每个遥测值占2个字节

        Debug("{}:{} IFrame YC 0x15", connIP, connPort);
        analogSOE();
        break;
      case 0x23:  // 遥测：带CP56Time2a时标的测量值，标度化值
        // Debug("I帧 遥测：带CP56Time2a时标的测量值，标度化值");
        if (recvBuf[8] == 0x03) {
          // analogTimeDial();
        }
        break;
      case 0x24:  // 遥测：带时标的短浮点数
        // Debug("I帧 遥测：带时标的短浮点数");
        if (recvBuf[8] == 0x03) {
          // analogTimeShortDial();
        }
      case 0x01:  // 遥信：不带时标的单点遥信，每个遥信占1个字节
                  // Debug("I帧 遥信：不带时标的单点遥信，每个遥信占1个字节");
      case 0x03:  // 遥信：不带时标的双点遥信，每个遥信占1个字节
        Debug("{}:{} IFrame YX 0x01 | 0x03", connIP, connPort);
        if (recvBuf[8] == 0x14) {
          allCallDigit();
        } else if (recvBuf[8] == 0x03 || recvBuf[8] == 0x01) {
          allCallDigit();
        }
        break;
      case 0x02:  // SOE：带3个字节短时标的单点信息
                  // Debug("I帧 SOE：带3个字节短时标的单点信息");
      case 0x04:  // SOE：带3个字节短时标的双点点信息
        // Debug("I帧 SOE：带3个字节短时标的双点点信息");
        if (recvBuf[6] == 0x03) {
          // digitTimeShortDial();
        }
        break;
      case 0x1E:  // SOE：带CP56Time2a（7个字节）时标的单点信息
                  // Debug("I帧 SOE：带CP56Time2a（7个字节）时标的单点信息");
      case 0x1F:  // SOE：带CP56Time2a（7个字节）时标的双点信息
        // Debug("I帧 SOE：带CP56Time2a（7个字节）时标的双点信息");
        if (recvBuf[8] == 0x03) {
          // digitTimeDial();
        }
        break;
      case 0x0F:  // 电能：不带时标的电能脉冲计数,每个值占5个字节
        Debug("{}:{} IFrame Electric 0x0F", connIP, connPort);
        analogElectric();
        break;
      case 0x64:  // 其他：召唤全数据
        if (recvBuf[8] == 0x07) {
          //总召唤确认帧
          enAllCall = enDoing;
          Info("{}:{} IFrame AllCall start ...", connIP, connPort);
        } else if (recvBuf[8] == 0x0A) {
          //总召唤结束
          enAllCall = enUnStart;
          SetNextExecTime(RequestType::IAllCallStart);
          Info("{}:{} IFrame AllCall end ...", connIP, connPort);
        }
        break;
      case 0x65:  // 其他：召唤全电度
        if (recvBuf[8] == 0x07) {
          //电度召唤确认帧
          enElectricCall = enDoing;
          Info("{}:{} IFrame ElectricCall start ...", connIP, connPort);
        } else if (recvBuf[8] == 0x0a) {
          //电度总召唤结束
          enElectricCall = enUnStart;
          SetNextExecTime(RequestType::IAllCallStartElectric);
          Info("{}:{} IFrame ElectricCall end ...", connIP, connPort);
        }
        break;
      default:
        Error("{}:{} IFrame no support", connIP, connPort);
        break;
    }

    infoACK();
  }

  return true;
}

// I帧总召唤
int IEC104model::allCallStart() {
  pack(RequestType::IAllCallStart);
  nSendSeq += 2;

  return SendData();
}

// I帧电度总召唤
int IEC104model::allCallStartElectric() {
  pack(RequestType::IAllCallStartElectric);
  nSendSeq += 2;

  return SendData();
}

// S帧数据确认
int IEC104model::infoACK() {
  recvCount++;
  if (recvCount < iConfig_ACKCount) {
    return 0;
  }
  recvCount = 0;

  pack(RequestType::SInfoACK);

  return SendData();
}

// U帧start
int IEC104model::LinkStart() {
  isIec104Started = false;
  enAllCall = CallProcess::enUnStart;
  enElectricCall = CallProcess::enUnStart;
  nSendSeq = 0;
  nRecvSeq = 0;
  recvCount = 0;
  nNoResponseCount = 0;

  pack(RequestType::UStart);

  return SendData();
}

// U帧test
int IEC104model::UTest() {
  pack(RequestType::UTest);

  return SendData();
}

void IEC104model::UpdateRecvSeq() {
  nRecvSeq = Char2ToUShort(recvBuf[2], recvBuf[3]);
}

int IEC104model::analogSOE() {
  uint8_t bLen = recvBuf[7] & 0x7f;
  uint8_t order = recvBuf[7] >> 7;
  std::map<std::string, std::string> spotValiMap;

  if (order) {
    ushort address = Char2ToUShort(recvBuf[12], recvBuf[13]);
    // 连续
    for (int i = 0; i < bLen; i++) {
      short fVal = Char2ToShort(recvBuf[15 + i * 2], recvBuf[16 + i * 2]);
      Debug("{}:{} YC address:{} val:{}", connIP, connPort,
            std::to_string(address), std::to_string(fVal));
      spotValiMap.insert(
          std::make_pair(std::to_string(address), std::to_string(fVal)));
      address++;
    }
  }
  // add by zhaofuxiang@20160815
  else {
    // 不连续
    for (int i = 0; i < bLen; i++) {
      ushort address = Char2ToUShort(recvBuf[12 + i * 5], recvBuf[13 + i * 5]);
      short fVal = Char2ToShort(recvBuf[15 + i * 2], recvBuf[16 + i * 2]);
      Debug("{}:{} YC address:{} val:{}", connIP, connPort,
            std::to_string(address), std::to_string(fVal));
      spotValiMap.insert(
          std::make_pair(std::to_string(address), std::to_string(fVal)));
    }
  }
  SetValToSpotValueManager(spotValiMap);

  return 0;
}

int IEC104model::analogDial() {
  uint8_t bLen = recvBuf[7] & 0x7f;
  std::map<std::string, std::string> spotValiMap;

  for (int i = 0; i < bLen; i++) {
    if ((16 + i * 6) >= recvBuf.size()) {
      break;
    }
    ushort address = Char2ToUShort(recvBuf[12 + i * 6], recvBuf[13 + i * 6]);
    short fVal = Char2ToShort(recvBuf[15 + i * 6], recvBuf[16 + i * 6]);
    Debug("{}:{} YC address:{} val:{}", connIP, connPort,
          std::to_string(address), std::to_string(fVal));
    std::cout << "YC address:" + std::to_string(address) +
                     " val:" + std::to_string(fVal)
              << std::endl;
    spotValiMap.insert(
        std::make_pair(std::to_string(address), std::to_string(fVal)));
  }
  SetValToSpotValueManager(spotValiMap);

  return 0;
}

int IEC104model::analogElectric() {
  uint8_t bLen = recvBuf[7] & 0x7f;
  uint8_t order = recvBuf[7] >> 7;
  ushort address = Char2ToUShort(recvBuf[12], recvBuf[13]);
  std::map<std::string, std::string> spotValiMap;

  if (order) {
    for (int i = 0; i < bLen; i++) {
      if ((18 + i * 5) >= recvBuf.size()) {
        break;
      }
      float fVal = Char4ToFloat(recvBuf[15 + i * 5], recvBuf[16 + i * 5],
                                recvBuf[17 + i * 5], recvBuf[18 + i * 5]);
      Debug("{}:{} Dianliang address:{} val:{}", connIP, connPort,
            std::to_string(address), std::to_string(fVal));
      std::cout << "Dianliang address:" + std::to_string(address) +
                       " val:" + std::to_string(fVal)
                << std::endl;
      spotValiMap.insert(
          std::make_pair(std::to_string(address), std::to_string(fVal)));
      address++;
    }
  }

  SetValToSpotValueManager(spotValiMap);

  return 0;
}

int IEC104model::allCallDigit() {
  uint8_t bLen = recvBuf[7] & 0x7f;
  uint8_t order = recvBuf[7] >> 7;
  ushort address = Char2ToUShort(recvBuf[12], recvBuf[13]);
  uint8_t iVal = 0;

  std::map<std::string, std::string> spotValiMap;
  if (order) {
    for (int i = 0; i < bLen; i++) {
      if ((15 + i) >= recvBuf.size()) {
        break;
      }
      if (recvBuf[6] == 0x01) {
        iVal = recvBuf[15 + i] & 1;
      } else if (recvBuf[6] == 0x03) {
        iVal = recvBuf[15 + i] & 3;
      } else {
        continue;
      }

      Debug("{}:{} YX address:{} val:{}", connIP, connPort,
            std::to_string(address), std::to_string(iVal));
      std::cout << "YX address:" + std::to_string(address) +
                       " val:" + std::to_string(iVal)
                << std::endl;
      spotValiMap.insert(
          std::make_pair(std::to_string(address), std::to_string(iVal)));
      address++;
    }
  } else {
    for (int i = 0; i < bLen; i++) {
      if ((15 + i * 4) >= recvBuf.size()) {
        break;
      }
      address = Char2ToUShort(recvBuf[12 + i * 4], recvBuf[13 + i * 4]);
      if (recvBuf[6] == 0x01) {
        iVal = recvBuf[15 + i * 4] & 1;
      } else if (recvBuf[6] == 0x03) {
        iVal = recvBuf[15 + i * 4] & 3;
      } else {
        continue;
      }
      Debug("{}:{} YX address:{} val:{}", connIP, connPort,
            std::to_string(address), std::to_string(iVal));
      std::cout << "YX address:" + std::to_string(address) +
                       " val:" + std::to_string(iVal)
                << std::endl;
      spotValiMap.insert(
          std::make_pair(std::to_string(address), std::to_string(iVal)));
    }
  }

  SetValToSpotValueManager(spotValiMap);

  return 0;
}

int IEC104model::allCallAnalog() {
  uint8_t bLen = recvBuf[7] & 0x7f;
  uint8_t order = recvBuf[7] >> 7;

  ushort address = Char2ToUShort(recvBuf[12], recvBuf[13]);
  std::map<std::string, std::string> spotValiMap;
  float fVal = 0;
  if (order) {
    for (int i = 0; i < bLen; i++) {
      if ((18 + i * 5) >= recvBuf.size()) {
        break;
      }
      fVal = Char4ToFloat(recvBuf[15 + i * 5], recvBuf[16 + i * 5],
                          recvBuf[17 + i * 5], recvBuf[18 + i * 5]);
      Debug("{}:{} YC address:{} val:{}", connIP, connPort,
            std::to_string(address), std::to_string(fVal));
      std::cout << "YC address:" + std::to_string(address) +
                       " val:" + std::to_string(fVal)
                << std::endl;
      spotValiMap.insert(
          std::make_pair(std::to_string(address), std::to_string(fVal)));
      address++;
    }
  } else {
    for (int i = 0; i < bLen; i++) {
      if ((18 + i * 8) >= recvBuf.size()) {
        break;
      }
      address = Char2ToUShort(recvBuf[12 + i * 8], recvBuf[13 + i * 8]);
      fVal = Char4ToFloat(recvBuf[15 + i * 8], recvBuf[16 + i * 8],
                          recvBuf[17 + i * 8], recvBuf[18 + i * 8]);
      Debug("{}:{} YC address:{} val:{}", connIP, connPort,
            std::to_string(address), std::to_string(fVal));
      std::cout << "YC address:" + std::to_string(address) +
                       " val:" + std::to_string(fVal)
                << std::endl;
      spotValiMap.insert(
          std::make_pair(std::to_string(address), std::to_string(fVal)));
    }
  }

  SetValToSpotValueManager(spotValiMap);

  return 0;
}

FrameType IEC104model::GetFrameType() {
  if ((recvBuf[2] & 1) == 0) {
    // i格式
    return FrameType::enIFrame;
  } else if ((recvBuf[2] & 3) == 3) {
    // U 格式
    return FrameType::enUFrame;
  } else if ((recvBuf[2] & 1) == 1) {
    // S格式
    return FrameType::enSFrame;
  }
  return FrameType::enNoDefine;
}

UFrameType IEC104model::GetUFrameType() {
  UFrameType uFrameType;
  switch (recvBuf[2]) {
    case 0x07:
      uFrameType = enU_Start;
      break;
    case 0x0b:
      uFrameType = enU_StartAck;
      break;
    case 0x13:
      uFrameType = enU_Stop;
      break;
    case 0x23:
      uFrameType = enU_StopAck;
      break;
    case 0x43:
      uFrameType = enU_Test;
      break;
    case 0x83:
      uFrameType = enU_TestAck;
      break;
    default:
      uFrameType = enU_Other;
  }
  return uFrameType;
}

int IEC104model::SendData() {
  transfer_->Flush();
  std::string sendStr = HexArray2String(sendBuf);

  Info("{}:{} SEND:{}", connIP, connPort, sendStr);
  std::cout << "SEND:" << sendStr << std::endl;
  int rc = transfer_->Send((const char *)sendBuf.data(), sendBuf.size());
  if (rc <= 0) {
    return CommandStatus::kStatusSendFail;
  }

  return CommandStatus::kStatusOK;
}

int IEC104model::RecvData() {
  char buffer[2048];
  recvBuf.clear();
  bool done = false;
  bool firstRcv = true;

  for (;;) {
    //第一次接收超时按照Transfer设置的Timeout，受到数据后超时按250ms
    int sz = transfer_->Recv(buffer, 1, firstRcv ? 1000 : 100);
    if (sz <= 0) {
      break;
    }
    firstRcv = false;

    if (buffer[0] != 0x68) {
      continue;
    }

    sz = transfer_->Recv(&buffer[1], 1, 100);
    if (sz <= 0) {
      break;
    }

    ushort dataLen = buffer[1];
    sz = transfer_->Recv(&buffer[2], dataLen, 500);

    int length = dataLen + 2;
    recvBuf.resize(length);
    std::memcpy(&recvBuf[0], buffer, length);

    if (sz == dataLen) {
      done = true;
    }

    break;
  }
  std::string recvStr = HexArray2String(recvBuf);
  Info("{}:{} RECV:{}", connIP, connPort, recvStr);
  std::cout << "RECV:" << recvStr << std::endl;

  if (!done) {
    if (recvBuf.size() > 0) {
      return CommandStatus::kStatusResponseErr;  //回包错误
    }
    return CommandStatus::kStatusNoResponse;  //没有回包
  }
  if (recvBuf.size() < 6) {
    return CommandStatus::kStatusResponseErr;  //回包错误
  }
  //解析测点
  return CommandStatus::kStatusOK;
}

void IEC104model::SetValToSpotValueManager(
    std::map<std::string, std::string> spotValiMap) {
  if (spotValiMap.size() == 0) {
    return;
  }

  SpotValue brdVal;
  brdVal.resource_id = board_id_;
  brdVal.status = XbrotherStatus::Normal;
  brdVal.value = std::to_string((int)brdVal.status);
  brdVal.timestamp = std::time(nullptr);

  std::vector<SpotValue> valList;

  for (auto iter = spotValiMap.begin(); iter != spotValiMap.end(); iter++) {
    auto cmdInfo = spotInfoMap.find(iter->first);
    if (cmdInfo != spotInfoMap.end()) {
      SpotValue spotVal;

      spotVal.id = cmdInfo->second->id;
      spotVal.resource_id = cmdInfo->second->resource_id;
      spotVal.status = XbrotherStatus::Normal;
      spotVal.value = iter->second;
      spotVal.timestamp = std::time(nullptr);
      valList.push_back(spotVal);
    }
  }

  SpotValueManager::Instance().AddValue(brdVal, valList);
}

bool IEC104model::CanExecCommand(RequestType reqType) {
  std::chrono::_V2::system_clock::time_point nowTime =
      std::chrono::system_clock::now();
  std::time_t timeNow = std::chrono::_V2::system_clock::to_time_t(nowTime);

  for (auto &cmdStruct : cmdInfosVec) {
    if (cmdStruct->reqType == reqType) {
      if (cmdStruct->execTime == 0 || cmdStruct->execTime <= timeNow) {
        return true;
      }
    }
  }
  return false;
}

bool IEC104model::SetNextExecTime(RequestType reqType) {
  std::chrono::_V2::system_clock::time_point nowTime =
      std::chrono::system_clock::now();
  std::time_t timeNow = std::chrono::_V2::system_clock::to_time_t(nowTime);
  for (auto &cmdStruct : cmdInfosVec) {
    if (cmdStruct->reqType == reqType) {
      cmdStruct->execTime = timeNow + cmdStruct->nextExecTime;
      return true;
    }
  }
  return false;
}

int IEC104model::unpack() {
  bool hasHead = false;
  int i = 0;
  for (; i < recvBuf.size(); i++) {
    if (recvBuf[i] == 0x68) {
      hasHead = true;
      break;
    }
  }
  if (!hasHead) {
    recvBuf.clear();
    return 0;
  }

  if (i < recvBuf.size()) {
    int dataLen = recvBuf[i + 1];
    if (dataLen <= recvBuf.size() - i - 1) {
      recvBuf.erase(recvBuf.begin(), recvBuf.begin() + i);
      return 1;
    }
  }

  return 0;
}

void IEC104model::pack(RequestType reqType) {
  switch (reqType) {
    case RequestType::UStart: {
      sendBuf.resize(6);
      sendBuf[0] = 0x68;
      sendBuf[1] = 0x04;
      sendBuf[2] = 0x07;
      sendBuf[3] = 0x00;
      sendBuf[4] = 0x00;
      sendBuf[5] = 0x00;
    } break;
    case RequestType::IAllCallStart: {
      sendBuf.resize(16);
      sendBuf[0] = 0x68;
      sendBuf[1] = 0x0E;
      sendBuf[2] = (nSendSeq >> 8) & 0xff;
      sendBuf[3] = (nSendSeq >> 0) & 0xff;
      sendBuf[4] = (nRecvSeq >> 8) & 0xff;
      sendBuf[5] = (nRecvSeq >> 0) & 0xff;
      sendBuf[6] = 0x64;
      sendBuf[7] = 0x01;
      sendBuf[8] = 0x06;
      sendBuf[9] = 0x00;
      sendBuf[10] = iConfig_Addr;
      sendBuf[11] = 0x00;
      sendBuf[12] = 0x00;
      sendBuf[13] = 0x00;
      sendBuf[14] = 0x00;
      sendBuf[15] = 0x14;
    } break;
    case RequestType::IAllCallStartElectric: {
      sendBuf.resize(16);
      sendBuf[0] = 0x68;
      sendBuf[1] = 0x0E;
      sendBuf[2] = (nSendSeq >> 8) & 0xff;
      sendBuf[3] = (nSendSeq >> 0) & 0xff;
      sendBuf[4] = (nRecvSeq >> 8) & 0xff;
      sendBuf[5] = (nRecvSeq >> 0) & 0xff;
      sendBuf[6] = 0x65;
      sendBuf[7] = 0x01;
      sendBuf[8] = 0x06;
      sendBuf[9] = 0x00;
      sendBuf[10] = iConfig_Addr;
      sendBuf[11] = 0x00;
      sendBuf[12] = 0x00;
      sendBuf[13] = 0x00;
      sendBuf[14] = 0x00;
      sendBuf[15] = 0x01;
    } break;
    case RequestType::UTest: {
      sendBuf.resize(6);
      sendBuf[0] = 0x68;
      sendBuf[1] = 0x04;
      sendBuf[2] = 0x43;
      sendBuf[3] = 0x00;
      sendBuf[4] = 0x00;
      sendBuf[5] = 0x00;
    } break;
    case RequestType::SInfoACK: {
      sendBuf.resize(6);
      sendBuf[0] = 0x68;
      sendBuf[1] = 0x04;
      sendBuf[2] = 0x01;
      sendBuf[3] = 0x00;
      sendBuf[4] = (nRecvSeq >> 8) & 0xff;
      sendBuf[5] = (nRecvSeq >> 0) & 0xff;
    } break;
    default:
      Error("未识别的命令类型。%d", reqType);
      break;
  }
}