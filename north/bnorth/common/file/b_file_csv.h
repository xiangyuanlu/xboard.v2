#pragma once
#include <string>

#include "b_file.h"

namespace xbrother {
namespace xboard {

class BFileCsv : public IBFile {
 public:
  BFileCsv();
  ~BFileCsv();

  int Init() override;

  int Save(const std::string& path, const SPDataInfo& data) override;

  int Save(const std::string& path, const std::string& data) override;

};
}  // namespace xboard
}  // namespace xbrother