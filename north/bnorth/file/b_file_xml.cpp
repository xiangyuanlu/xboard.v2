#pragma once
#include "b_file_xml.h"

#include <string>

namespace xbrother {
namespace xboard {

BFileXml::BFileXml() {}
BFileXml::~BFileXml() {}

int BFileXml::Init() {
  return 0;
}

int BFileXml::CreateFile(const std::string& path) {
  return 0;
}

int BFileXml::Save(const std::string& path, const SPDataInfo& data) {
  return 0;
}

int BFileXml::Save(const std::string& path, const std::string& data) {
  return 0;
}

}  // namespace xboard
}  // namespace xbrother