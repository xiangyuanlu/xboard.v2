#include "b_file_csv.h"

#include <chrono>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>

#include "pkg/util/file/file.h"
#include "pkg/util/system/system.h"

namespace xbrother {
namespace xboard {

BFileCsv::BFileCsv() {}
BFileCsv::~BFileCsv() {}

int BFileCsv::Init(const std::string& path, const std::string& SUID) { return 0; }

int BFileCsv::SaveHistory(const std::string& path, const BaseData& data) { return 0; }

int BFileCsv::SaveHis(const std::string& path, const BaseData& data) { return 0; }

int BFileCsv::Reset(const std::string& path) { return 0; }

int BFileCsv::SetParam(const std::string& type, const std::string& param) { return 0; }

// int BFileCsv::Save(const std::string &path, const SPDataInfo &data) {
//   if (path.empty()) {
//     return -1;
//   }
//   std::ofstream file(path.c_str(), std::ios::app);
//   /*int spac = 20;
//   file<<std::left<<std::setw(spac)
//   <<"序号"<<std::setw(spac+10)
//   <<"时间"<<std::setw(spac)
//   <<"设备id"<<std::setw(spac)
//   <<"监控点ip"<<std::setw(spac)
//   <<"系列号"<<std::setw(spac)
//   <<"描述"<<std::setw(spac)
//   <<"值类型"<<std::setw(spac)
//   <<"值"<<std::endl;
//   //file<<line;
//   file <<std::left<<std::setw(spac)
//   << "0" <<std::setw(spac)
//   <<data.time<<std::setw(spac)
//   <<data.deviceID<<std::setw(spac)
//   <<data.spID<<std::setw(spac)
//   <<data.signalNum<<std::setw(spac)
//   <<data.spDesc<<std::setw(spac)
//   <<data.signalNum<<std::setw(spac)
//   <<dat.value<<std::endl;*/

//   std::string strline;
//   strline += "0\t";
//   strline += data.deviceID + "\t";
//   strline += data.spID + "\t";
//   strline += data.signalNum + "\t";
//   strline += data.valType + "\t";
//   strline += data.value + "\t";
//   strline += data.time + "\t\t";
//   strline += data.spDesc + "\t";
//   file << strline << std::endl;
//   return 0;
// }
// int BFileCsv::Save(const std::string &path, const std::string &data) {
//   if (path.empty()) {
//     return -1;
//   }
//   std::ofstream file(path.c_str(), std::ios::app);
//   file << data << std::endl;
//   return 0;
// }

// int BFileCsv::Save(const std::string &path, const TelcomHistoryData &data) { return 0; }
// int BFileCsv::Save(const std::string &path, const TelcomHisData &data) { return 0; }

}  // namespace xboard
}  // namespace xbrother