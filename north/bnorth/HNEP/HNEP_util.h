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

class HNEPStringConverter : public IStringConverter {
 public:
  HNEPStringConverter(const std::shared_ptr<SoapTemplate>& soapTemplate) : m_template(soapTemplate) {}

  std::string ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader);

  std::string ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader, std::string& outStr);

 protected:
  std::shared_ptr<SoapTemplate> m_template;
};

}  // namespace hnep_util
}  // namespace xboard
}  // namespace xbrother