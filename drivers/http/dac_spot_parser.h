#pragma once

#include <memory>
#include <string>
#include <variant>
#include <mutex>

#include "spot_parse.h"
#include "spot.h"

class DacSpotParser : public ISpotParser {
  public:
  DacSpotParser(std::shared_ptr<Spot> spot, std::string &parseParam);
  ~DacSpotParser() = default;

  bool Parse(const unsigned char *data, size_t t, std::variant<int64_t, double, std::string> &value);
  bool ParseWithDebug(const unsigned char *data, size_t t, std::variant<int64_t, double, std::string> &result) { return true; }

  private:
  std::weak_ptr<Spot> spot_;
  std::string parseParam_;
};