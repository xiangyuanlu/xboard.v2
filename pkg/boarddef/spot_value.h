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

enum XbrotherComReason : unsigned char {
  OK = 0,
  NoResponse,
  CheckError,
  LengthError,
  BitsError,
  OtherError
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
  uint64_t reserve1;        //预留1 //页面统计占用
  uint64_t reserve2;        //预留2 //unit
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

  SpotValue(uint16_t qual, uint16_t s_type, uint32_t lab, uint64_t t_s,
            uint64_t t_ms, uint64_t c_ms, uint32_t index, XbrotherStatus sts,
            const std::string &res_id, const std::string &std_id,
            const std::string &val, uint8_t reason_cm)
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
        value(val),
        reserve1(reason_cm) {
    reserve3 = "";
    reserve4 = "";
  }

  //value_type 1 int 2 double 3 string  2 bit
  SpotValue(uint16_t qual, uint16_t s_type, uint32_t lab, uint64_t t_s,
            uint64_t t_ms, uint64_t c_ms, uint32_t index, XbrotherStatus sts,
            const std::string &res_id, const std::string &std_id,
            const std::string &val, uint8_t reason_cm,uint8_t value_type)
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
        value(val),
        reserve1(reason_cm),
        reserve2(value_type) {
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

  SpotValue(const std::string &sid, uint32_t i, const std::string &r,
            const std::string &v, XbrotherStatus s, uint64_t t, uint16_t q,
            uint64_t tm, uint8_t reason_cm)
      : standard_id(sid),
        id(i),
        resource_id(r),
        value(v),
        status(s),
        timestamp(t),
        quality(q),
        time_ms(tm),
        reserve1(reason_cm) {
    spot_type = 0;
    labels = 0;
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

  SpotValue(const std::string &sid, uint32_t i, const std::string &r,
            const std::string &v, XbrotherStatus s, uint64_t t,
            uint8_t reason_cm)
      : standard_id(sid),
        id(i),
        resource_id(r),
        value(v),
        status(s),
        timestamp(t),
        reserve1(reason_cm) {
    quality = 0;
    labels = 0;
    time_ms = t * 1000;
    collect_ms = t * 1000;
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

struct OrderMetric {
  uint64_t id_;
  std::string decs_;
  uint64_t sum_count_;
  uint64_t no_response_count_;
  uint64_t check_error_count_;
  uint64_t not_enough_count_;
  uint64_t bits_error_count_;
  uint64_t other_error_count_;
  uint64_t sum_send_interval_;
  uint64_t max_send_interval_;
  uint64_t average_send_interval_;
  uint64_t min_send_interval_;
  uint64_t last_collect_time_;

  OrderMetric() {
    id_ = 0;
    decs_ = "";
    sum_count_ = 0;
    no_response_count_ = 0;
    check_error_count_ = 0;
    not_enough_count_ = 0;
    bits_error_count_ = 0;
    other_error_count_ = 0;
    sum_send_interval_ = 0;
    max_send_interval_ = 0;
    average_send_interval_ = 0;
    min_send_interval_ = 0;
    last_collect_time_ = 0;
  }

  OrderMetric(uint64_t id, const std::string &decs, uint64_t sum_count,
              uint64_t no_response_count, uint64_t check_error_count,
              uint64_t not_enough_count, uint64_t bits_error_count,
              uint64_t other_error_count, uint64_t sum_send_interval,
              uint64_t last_collect_time, uint64_t max_send_interval,
              uint64_t average_send_interval, uint64_t min_send_interval)
      : id_(id),
        decs_(decs),
        sum_count_(sum_count),
        no_response_count_(no_response_count),
        check_error_count_(check_error_count),
        not_enough_count_(not_enough_count),
        bits_error_count_(bits_error_count),
        other_error_count_(other_error_count),
        sum_send_interval_(sum_send_interval),
        last_collect_time_(last_collect_time),
        max_send_interval_(max_send_interval),
        average_send_interval_(average_send_interval),
        min_send_interval_(min_send_interval) {}

  OrderMetric &operator=(const OrderMetric &other) {
    if (this == &other) {
      return *this;
    }
    id_ = other.id_;
    decs_ = other.decs_;
    sum_count_ = other.sum_count_;
    no_response_count_ = other.no_response_count_;
    check_error_count_ = other.check_error_count_;
    not_enough_count_ = other.not_enough_count_;
    bits_error_count_ = other.bits_error_count_;
    other_error_count_ = other.other_error_count_;
    sum_send_interval_ = other.sum_send_interval_;
    last_collect_time_ = other.last_collect_time_;
    max_send_interval_ = other.max_send_interval_;
    average_send_interval_ = other.average_send_interval_;
    min_send_interval_ = other.min_send_interval_;
    return *this;
  }
};

struct BoardMetric {
  std::string resource_id_;
  uint64_t sum_count_;
  uint64_t no_response_count_;
  uint64_t check_error_count_;
  uint64_t not_enough_count_;
  uint64_t bits_error_count_;
  uint64_t other_error_count_;
  uint64_t average_collect_interval_;
  uint64_t max_collect_interval_;
  uint64_t min_collect_interval_;
  uint64_t colloct_whole_times_;
  uint64_t colloct_whole_interval_sum_;
  uint64_t board_collect_begin_;

  BoardMetric() {
    resource_id_ = "";
    sum_count_ = 0;
    no_response_count_ = 0;
    check_error_count_ = 0;
    not_enough_count_ = 0;
    bits_error_count_ = 0;
    other_error_count_ = 0;
    average_collect_interval_ = 0;
    max_collect_interval_ = 0;
    min_collect_interval_ = 0;
    colloct_whole_times_ = 0;
    colloct_whole_interval_sum_ = 0;
    board_collect_begin_ = 0;
  }

  BoardMetric(const std::string &resource_id, uint64_t sum_count,
              uint64_t no_response_count, uint64_t check_error_count,
              uint64_t not_enough_count, uint64_t bits_error_count,
              uint64_t other_error_count)
      : resource_id_(resource_id),
        sum_count_(sum_count),
        no_response_count_(no_response_count),
        check_error_count_(check_error_count),
        not_enough_count_(not_enough_count),
        bits_error_count_(bits_error_count),
        other_error_count_(other_error_count) {}
  BoardMetric &operator=(const BoardMetric &other) {
    if (this == &other) {
      return *this;
    }
    resource_id_ = other.resource_id_;
    sum_count_ = other.sum_count_;
    no_response_count_ = other.no_response_count_;
    check_error_count_ = other.check_error_count_;
    not_enough_count_ = other.not_enough_count_;
    bits_error_count_ = other.bits_error_count_;
    other_error_count_ = other.other_error_count_;
    average_collect_interval_ = other.average_collect_interval_;
    max_collect_interval_ = other.max_collect_interval_;
    min_collect_interval_ = other.min_collect_interval_;
    colloct_whole_times_ = other.colloct_whole_times_;
    colloct_whole_interval_sum_ = other.colloct_whole_interval_sum_;
    board_collect_begin_ = other.board_collect_begin_;
    return *this;
  }
  bool operator==(const BoardMetric &other) const {
    return this->resource_id_ == other.resource_id_;
  }
};
struct BoardMetricHash {
  size_t operator()(const BoardMetric &k) const {
    return std::hash<std::string>()(k.resource_id_);
  }
};