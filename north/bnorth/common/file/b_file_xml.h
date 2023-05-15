#pragma once
#include <string>

#include "b_file.h"

namespace xbrother {
namespace xboard {

class BFileXml : public IBFile {
 public:
  BFileXml();
  ~BFileXml();

  int Init(std::string path) override;

  int SaveHistory(const std::string& path, const BaseData& data) override;

  int SaveHis(const std::string& path, const BaseData& data) override;

  int Rset() override{};
};
}  // namespace xboard
}  // namespace xbrother