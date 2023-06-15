#include "b_file_xml.h"

#include <fstream>
#include <iostream>
#include <string>

#include "pkg/util/log/log.h"
namespace xbrother {
namespace xboard {

BFileXml::BFileXml() {}
BFileXml::~BFileXml() {}

int BFileXml::Init(const std::string& path, const std::string& SUID) { return 0; }

int BFileXml::SaveHistory(const std::string& path, const BaseData& data) { return 0; }

int BFileXml::SaveHis(const std::string& path, const BaseData& data) { return 0; }

int BFileXml::Reset(const std::string& path) { return 0; }

int BFileXml::SetParam(const std::string& type, const std::string& param) { return 0; }

}  // namespace xboard
}  // namespace xbrother