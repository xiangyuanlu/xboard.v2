class SpotParser
{
  double rate_;
  IConverter converter_;
  EncodeFunc encode_;
  DecodeFunc decode_;
};

// 包含测点解码（解析函数）、变比、转换处理
class ISpotParser
{
public:
  ISpotParser(){};

  virtual ~ISpotParser(){};

  virtual bool Parse(const Spot &spot, const unsigned char *data, size_t t, bool debug, string &result) = 0;

  virtual bool Parse(const Spot &spot, const std::vector<unsigned char> &data, bool flag, string &result) = 0;

  virtual bool Parse(const Spot &spot, const string &data) = 0;

  virtual bool ParseWithDebug(const Spot &spot, const unsigned char *data, size_t t, string &result) = 0;
};

class SpotParser : public ISpotParser
{
public:
  SpotParser(){};

  virtual ~SpotParser(){};

protected:
  double rate_;
  IConverter converter_;
  EncodeFunc encode_;
  DecodeFunc decode_;
};

class Spot
{
public:
  uint32_t id; //  测点序号
  string resource_id;
  string name;
  XbrotherSpotType spot_type;
  XbrotherValueType value_type;
  SpotParser spot_parser_;
  uint32_t command_id;

//缺解析所需参数，偏移量、长度、等。后续补上

  /***********************/
  SpotValue spot_value_;
  bool can_publish_;

  Spot()
  {
  }
}

class Board {
public:
    Board() = delete;
    ~Board();

    shard_ptr<BoardInfo> board_info_;
    bool is_capture_packet_;
    uint8_t retry_times;         // 重试次数

    list<shared_ptr<Spot>> read_spots_;
    list<shared_ptr<Spot>> write_spots_;
    list<shared_ptr<CommandInfo>> read_commands_;
    list<shared_ptr<CommandInfo>> write_commands_;       
};