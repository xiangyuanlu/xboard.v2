#include "b_alarm_history.h"

#include <fstream>
#include <iomanip>

#include "../file/b_file_csv.h"
#include "pkg/error/error_code.h"
#include "pkg/util/system/system.h"

namespace xbrother {
namespace xboard {
BAlarmHistory::BAlarmHistory() {
  m_file = std::make_shared<BFileCsv>();
}
BAlarmHistory::~BAlarmHistory() {}

int BAlarmHistory::AddAlarm(const EventInfo &event) {
  std::string strDate;
  if (!m_path.empty()) {
    strDate = m_path.substr(m_path.find("/Alarm/") + 1, sizeof("YYYYMMDD"));
  }
  if (m_path.empty() || IsOversized() || xbrother::util::IsNewDay(strDate)) {
    std::string strPath = "/Alarm/";
    std::string strDate = xbrother::util::GetDateFileName();
    strDate = strDate.substr(0, strDate.size() - 4);
    strPath += strDate;
    string strNum;
    if (m_path.empty() || xbrother::util::IsNewDay(strDate)) {
      strNum = "0001";
    } else {
      int tmpNum = atoi(m_path.substr(m_path.find("_alarm") + 1, 4).c_str());
      std::stringstream ss;
      ss << std::setw(4) << std::setfill('0') << tmpNum++;
      strNum = ss.str();
    }
    std::string fileName = "FSUID_alarm" + strNum + ".log";
    m_path = strPath + fileName;
  }
  //内容格式：serialNo|@id|@deviceID|@NMAlarmID|@AlarmTime|@AlarmLevel|@AlarmFlag|@AlarmDesc|@EventValule|@singenalNum|@AlarmRemark\n\r
  std::string strline;
  strline += event.guid + "|@";                                           // serialNo
  strline += event.resourceInfo.deviceID + "|@";                          // deviceID
  strline += event.ruleId + "|@";                                         // NMAlarmID
  strline += event.state.createtime + "|@";                               // AlarmTime
  strline += std::to_string(int(EnumLevel(event.level))) + "|@";          // AlarmLevel
  strline += (event.state.status == Status::Born ? "BEGIN|@" : "END|@");  // AlarmFlag
  strline += event.description + "|@";                                    // AlarmDesc
  strline += event.state.snapshot + "|@";                                 // EventValule
  strline += event.extends;                                               // AlarmRemark

  m_file->Save(m_path, strline);
  return SUCCESS_X;
}

int BAlarmHistory::GetAlarm(HistoryMap &historyAlarm) {
  return SUCCESS_X;
}
int BAlarmHistory::DelAlarm(const std::string &serialNo, const std::string &nmAlarmID) {
  return SUCCESS_X;
}

bool BAlarmHistory::IsOversized() {
  std::ifstream file(m_path, std::ios::binary | std::ios::ate);
  return file.tellg() > 1024 * 1024;
}

}  // namespace xboard
}  // namespace xbrother