#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "Poco/JSON/Parser.h"

namespace xbrother {
namespace util {
class Config {
  public:
    Config();

    bool Init(const std::string &filePath);

    std::string GetString(const std::string &module, const std::string &key) const;

    void GetModule(const std::string &module, std::unordered_map<std::string, std::string> &params) const;

    void GetList(const std::string &module, const std::string &key, std::vector<std::string> &l) const;

    ~Config();

  private:
    Poco::JSON::Parser parser_;
};
} // namespace util
} // namespace xbrother
