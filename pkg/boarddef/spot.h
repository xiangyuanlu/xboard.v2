//
// Created by zhangyongchang on 2019/7/1.
//

#ifndef XBROTHER_SPOT_H
#define XBROTHER_SPOT_H
namespace xbrother
{
  enum XbrotherStatus : unsigned char
  {
    CommunicationError,
    Normal,
    StopCollect = 30
  };

  enum XbrotherValueType : unsigned char
  {
    VInt = 1,
    VFloat,
    VString
  };

  //1：参数（analog），2：状态(digit)，3：控制(control)，4：告警(alarm)，5：配置(config)
  enum XbrotherSpotType : unsigned char
  {
    SAnalog = 1,
    SDigit,
    SControl,
    SAlarm,
    SConfig
  };

  struct SpotValue
  {
    std::string resource_id;
    std::variant<int, double, string> value;
    XbrotherStatus status;
    uint64_t timestamp;
  };

  class SpotParser {
    double rate_;
    IConverter converter_;
    EncodeFunc encode_;
    DecodeFunc decode_;
  };


  class Spot : 
  {
  public:
    std::string GetName() = 0;

    std::string GetResource() = 0;

    int GetID()=0;

    std::string GetValue() = 0;

    uint8_t GetStatus() = 0;

    float GetQuality() = 0;

    int64_t GetTimestamp() = 0;

    uint32_t id_;                  //  测点序号
    std::string resource_id_;      //标准化id
    std::string name_;             //测点名称
    XbrotherSpotType spot_type_;   //测点类型
    XbrotherValueType value_type_; //测点值类型
    SpotParser spot_parser_;

    /***********************/
    SpotValue spot_value_;
    bool can_publish_;

    Spot()
    {
    }
  };

  


} // namespace xbrother
#endif //XBROTHER_SPOT_H
