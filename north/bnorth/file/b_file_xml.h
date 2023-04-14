#pragma once
#include <string>

#include "b_file.h"
#include "tinyxml2.h"

namespace xbrother {
namespace xboard {

class BFileXml : public IBFile {
 public:
  BFileXml();
  ~BFileXml();

  int Init() override;

  int CreateFile(const std::string& path) override;

  int Save(const std::string& path, const SPDataInfo& data) override;

  int Save(const std::string& path, const std::string& data) override;

 private:
  tinyxml2::XMLDocument m_xmlDoc;
};
}  // namespace xboard
}  // namespace xbrother