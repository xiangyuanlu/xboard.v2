#pragma once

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


// 包含测点解码（解析函数）、变比、转换处理
class ISpotParser {
public:
    ISpotParser() {};

    virtual ~ISpotParser() {};

    virtual bool Parse(const Spot &spot, const unsigned char *data, size_t t, bool debug, string &result) = 0;

    virtual bool Parse(const Spot &spot, const std::vector<unsigned char> &data, bool flag, string &result) = 0;

    virtual bool Parse(const Spot &spot, const string &data) = 0;

    virtual bool ParseWithDebug(const Spot &spot, const unsigned char *data, size_t t, string &result) = 0;
};
class SpotParser : public ISpotParser {
public:
    SpotParser() {};

    virtual ~SpotParser() {};

protected:
    double rate_;
    IConverter converter_;
    EncodeFunc encode_;
    DecodeFunc decode_;
};

class Spot {
public:
    uint32_t id;  //  测点序号
    string resource_id;
    string name;
    XbrotherSpotType spot_type;
    XbrotherValueType value_type;
    SpotParser spot_parser_;
    uint32_t command_id;

    /***********************/ 
    SpotValue spot_value_;   
    bool can_publish_;
    
    Spot() {

    }
};
  


} // namespace xbrother

