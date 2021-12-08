#pragma once
#include <string>
#include <vector>
// 包含测点解码（解析函数）、变比、转换处理
class ISpotParser {
 public:
  ISpotParser(){};

  virtual ~ISpotParser(){};

  virtual bool Parse(const Spot &spot, const unsigned char *data, size_t t,
                     bool debug, std::string &result) = 0;

  virtual bool Parse(const Spot &spot, const std::vector<unsigned char> &data,
                     bool flag, std::string &result) = 0;

  virtual bool Parse(const Spot &spot, const std::string &data) = 0;

  virtual bool ParseWithDebug(const Spot &spot, const unsigned char *data,
                              size_t t, std::string &result) = 0;
};

class SpotParser : public ISpotParser {
 public:
  SpotParser(){};

  ~SpotParser(){};

  bool Parse(const Spot &spot, const unsigned char *data, size_t t, bool debug,
             std::string &result) override;
  bool Parse(const Spot &spot, const std::vector<unsigned char> &data,
             bool flag, std::string &result) override;
  bool Parse(const Spot &spot, const std::string &data) override;
  bool ParseWithDebug(const Spot &spot, const unsigned char *data, size_t t,
                      std::string &result) override;

 protected:
  double rate_;
  IConverter converter_;
  EncodeFunc encode_;
  DecodeFunc decode_;
};