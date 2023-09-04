#pragma once

#include <memory>
#include <string>
#include <variant>

#include "spot_parse.h"

class DacSpotParser : public ISpotParser {
  public:
  DacSpotParser(std::shared_ptr<Board> brd, std::string &parseParam);
  ~DacSpotParser() = default;

  bool Parse(const unsigned char *data, size_t t, std::variant<int64_t, double, std::string> &value);
  bool ParseWithDebug(const unsigned char *data, size_t t, std::variant<int64_t, double, std::string> &result) { return true; }

  private:
  std::weak_ptr<Board> brd_;
  std::string parseParam_;
};