#pragma once

#include "internal/app/north/north_option_db.h"
#include "third_party/nlohmann_json-3.9.1/include/nlohmann/json.hpp"

namespace xbrother {
namespace xboard {

class NorthOptionDBFile : public INorthOptionDB {
  public:
  NorthOptionDBFile();

  ~NorthOptionDBFile() override;

  int Init(const std::string &conf);

  int GetAllOption(std::unordered_map<std::string, XnorthOption> &options);

  int UpdateOption(const std::string &id, const XnorthOption &option);

  int DeleteOption(const std::string &id);

  private:
  nlohmann::json m_jsondata;
};

}  // namespace xboard
}  // namespace xbrother
