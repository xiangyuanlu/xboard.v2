#include <memory>
#include <string>

#include "HNEP_message.h"
#include "hnep_file/hnep_file_conf.h"
#include "internal/app/event/event_struct.h"
#include "webservice/soap_converter.h"

namespace xbrother {
namespace xboard {
namespace hnep_util {

std::string CombineID(const std::string& spID, const std::string& spIndex);

std::shared_ptr<TAlarm> EventInfo2TAlarmInfo(std::shared_ptr<EventInfo>& eventInfo);

bool EventInfo2SaveEventInfo(std::shared_ptr<EventInfo>& eventInfo, HEEPEventData& data);

bool RuleID2SpotInfo(const std::string& ruleID, std::string& deviceID, std::string& spID, std::string& spNum);

std::string HNEPEscapeXML(const std::string& str);

bool UpdateFtpPath(std::string& ftpCfgPath, std::string& fileCfgPath);

//湖南电力xml内容有签名，只做了<>的转义
class HNEPStringConverter : public IStringConverter {
 public:
  HNEPStringConverter(const std::shared_ptr<SoapTemplate>& soapTemplate, const std::string& password)
      : m_template(soapTemplate), m_password(password) {}

  std::string ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader);

  std::string ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader, std::string& outStr);

 private:
  std::shared_ptr<SoapTemplate> m_template;
  std::string m_password;
};

}  // namespace hnep_util
}  // namespace xboard
}  // namespace xbrother