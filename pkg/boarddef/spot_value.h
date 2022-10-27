#pragma once

#include <memory>
#include <string>
#include <vector>

enum XbrotherStatus : unsigned char {
  UnKown = 0xff,
  CommunicationError = 0,
  Normal,
  Higher,
  AbnormalValue,
  Lower,
  ErrorData,
  Confirm,
  Event,
  StopCollect = 30
};

enum XbrotherValueType : unsigned char { VInt = 1, VFloat, VString };

// 1：参数（analog），2：状态(digit)，3：控制(control)，4：告警(alarm)，5：配置(config)
enum XbrotherSpotType : unsigned char {
  SAnalog = 1,
  SDigit,
  SControl,
  SAlarm,
  SConfig
};

struct SpotValue {
  uint32_t id;
  std::string resource_id;
  std::string value;
  XbrotherStatus status;
  uint64_t timestamp;
  uint16_t quality;
  int32_t labels;
  uint64_t time_ms;
  uint64_t reserve1;
  uint64_t reserve2;

  SpotValue() {
    quality = 0;
    time_ms = 0;
    labels = 0;
    reserve1 = 0;
    reserve2 = 0;
  }
  SpotValue(uint32_t i, const std::string &r, const std::string &v,
            XbrotherStatus s, uint64_t t)
      : id(i), resource_id(r), value(v), status(s), timestamp(t) {
    quality = 0;
    time_ms = 0;
    labels = 0;
    reserve1 = 0;
    reserve2 = 0;
  }
  SpotValue(uint32_t i, const std::string &r, const std::string &v,
            XbrotherStatus s, uint64_t t, uint16_t q, uint64_t tm)
      : id(i),
        resource_id(r),
        value(v),
        status(s),
        timestamp(t),
        quality(q),
        time_ms(tm) {
    labels = 0;
    reserve1 = 0;
    reserve2 = 0;
  }
};
struct SpotValueWrapper {
  SpotValueWrapper() : boardinfo(nullptr), spotvalues(nullptr) {}
  SpotValueWrapper(std::shared_ptr<SpotValue> BI,
                   std::shared_ptr<std::vector<SpotValue>> SV)
      : boardinfo(BI), spotvalues(SV) {}
  std::shared_ptr<SpotValue> boardinfo;                //设备信息
  std::shared_ptr<std::vector<SpotValue>> spotvalues;  //测点信息
};