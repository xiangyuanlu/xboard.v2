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

enum XbrotherValueType : unsigned char {
  VInt = 1,
  VFloat,
  VString
};

// 1：参数（analog），2：状态(digit)，3：控制(control)，4：告警(alarm)，5：配置(config)
enum XbrotherSpotType : unsigned char {
  SAnalog = 1,
  SDigit,
  SControl,
  SAlarm,
  SConfig
};

// 品质，按位表示，0:好值(Good)
// 1：无效（Invaild/Failure），2：旧值(OldData)，        3：超值域(OutOfRange)， 4：不一致(Inconsist)，
// 5:溢出(Overflow),          6:坏基准值(BadReference)，7：抖动(Oscillatory)，  8：源(Source:Process/Substituted)
enum XbrotherValueQuality : unsigned char {
  Good = 0,
  Invaild,
  OldData,
  OutOfRange,
  Inconsist,
  Overflow,
  BadReference,
  Oscillatory,
  Source
};

// 标签，未启用
enum XbrotherValueLable : unsigned char {
  NoLable = 0,
  Blocked,
  DeniedSwitchIn,
  DeniedSwitchInAndAtWork,
  DeniedOpenning,
  AtOverhaul,
  TestNormal,
  TestScheme,
  TestControl,
  TestSelect,
  TestOperate,
  Substitute,
  SettingGroup
};

struct SpotValue {
  uint16_t quality;         //品质
  uint16_t spot_type;       //测点类型
  uint32_t labels;          //标签  not use current
  uint64_t timestamp;       //时间 秒
  uint64_t time_ms;         //数据时间  毫秒
  uint64_t collect_ms;      //采集时间  毫秒
  uint64_t reserve1;        //预留1
  uint64_t reserve2;        //预留2
  uint32_t id;              //测点序号
  XbrotherStatus status;    //测点状态
  std::string resource_id;  // rid
  std::string standard_id;  //标准化ID
  std::string value;        //测点值  转换后
  std::string reserve3;     //预留3 substitute 占用
  std::string reserve4;     //预留4 simuliate  占用

  SpotValue() {
    quality = 0;
    spot_type = 0;
    labels = 0;
    timestamp = 0;
    time_ms = 0;
    collect_ms = 0;
    id = 0;
    status = XbrotherStatus::Normal;
    resource_id = "";
    standard_id = "";
    value = "";
    reserve1 = 0;
    reserve2 = 0;
    reserve3 = "";
    reserve4 = "";
  }

  SpotValue(uint16_t qual, uint16_t s_type, uint32_t lab, uint64_t t_s, uint64_t t_ms, uint64_t c_ms, uint32_t index, XbrotherStatus sts,
            const std::string &res_id, const std::string &std_id, const std::string &val)
      : quality(qual),
        spot_type(s_type),
        labels(lab),
        timestamp(t_s),
        time_ms(t_ms),
        collect_ms(c_ms),
        id(index),
        status(sts),
        resource_id(res_id),
        standard_id(std_id),
        value(val) {
    reserve1 = 0;
    reserve2 = 0;
    reserve3 = "";
    reserve4 = "";
  }

  SpotValue(const std::string &sid, uint32_t i, const std::string &r, const std::string &v, XbrotherStatus s, uint64_t t, uint16_t q, uint64_t tm)
      : standard_id(sid), id(i), resource_id(r), value(v), status(s), timestamp(t), quality(q), time_ms(tm) {
    spot_type = 0;
    labels = 0;
    reserve1 = 0;
    reserve2 = 0;
    reserve3 = "";
    reserve4 = "";
    collect_ms = tm;
  }
  
  SpotValue(const std::string &sid, uint32_t i, const std::string &r, const std::string &v, XbrotherStatus s, uint64_t t)
      : standard_id(sid), id(i), resource_id(r), value(v), status(s), timestamp(t) {
    quality = 0;
    labels = 0;
    reserve1 = 0;
    reserve2 = 0;
    time_ms = t*1000;
    collect_ms = t*1000;
    reserve3 = "";
    reserve4 = "";
  }
};
struct SpotValueWrapper {
  SpotValueWrapper() : boardinfo(nullptr), spotvalues(nullptr) {}
  SpotValueWrapper(std::shared_ptr<SpotValue> BI, std::shared_ptr<std::vector<SpotValue>> SV) : boardinfo(BI), spotvalues(SV) {}
  std::shared_ptr<SpotValue> boardinfo;                //设备信息
  std::shared_ptr<std::vector<SpotValue>> spotvalues;  //测点信息
};

