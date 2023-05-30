#pragma once
#include <string>

#include "b_file.h"

namespace xbrother {
namespace xboard {

class BFileCsv : public IBFile {
 public:
  BFileCsv();
  ~BFileCsv();

  int Init(const std::string path, const std::string& SUID = "") override;

  int SaveHistory(const std::string& path, const BaseData& data) override;

  int SaveHis(const std::string& path, const BaseData& data) override;

  int Reset() override;
};
}  // namespace xboard
}  // namespace xbrother