#include "CTCC_stdconfig_option.h"

#include "pkg/util/file/file.h"
#include "pkg/util/log/log.h"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml.hpp"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml_print.hpp"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml_utils.hpp"

namespace xbrother {
namespace xboard {

void StdConfigOption::SetSpot(SpotResource<SpotAttr>& spotResource) {
  spotResource.spotMessage.OptionID = OptionID;
  spotResource.spotMessage.AlarmLevel = AlarmLevel;
  spotResource.spotMessage.AlarmThreshold = AlarmThreshold;
  spotResource.spotMessage.StartDelay = StartDelay;
  spotResource.spotMessage.EndDelay = EndDelay;

  spotResource.spotMessage.Period = Period;
  spotResource.spotMessage.AbsoluteVal = AbsoluteVal;
  spotResource.spotMessage.RelativeVal = RelativeVal;
}

bool StdOptionHandler::LoadFile(const std::string& path) {
  if (!xbrother::util::FileExist(path)) {
    Error("bnorth: StdSPConfigOptionDic file: {} not exist!", path);
    return false;
  }
  rapidxml::file xmlFile(path.c_str());
  rapidxml::xml_document<> doc;
  try {
    doc.parse<0>(xmlFile.data());
  } catch (const std::exception& e) {
    Error("bnorth: StdSPConfigOptionDic file:{} parse error:{}", path, e.what());
    return false;
  }

  auto root = doc.first_node("StdSPConfigOptionDic");
  auto deviceListNode = root->first_node("DeviceTypeList");
  auto deviceNode = deviceListNode->first_node("DeviceType");
  while (deviceNode) {
    auto signalNode = deviceNode->first_node("Signal");
    while (signalNode) {
      std::string SPID = signalNode->first_attribute("SPID")->value();
      std::string SPName = signalNode->first_attribute("SPName")->value();
      if (SPID.size() < 8) continue;
      std::vector<StdConfigOption> vecCfg;
      auto OptionListNode = signalNode->first_node("OptionList");
      auto optionNode = OptionListNode->first_node("Option");

      while (optionNode) {
        StdConfigOption cfg;
        //<Option AbsoluteVal="0" AlarmLevel="3" AlarmThreshold="0.00000" EndDelay="300" OptionID="1" Period="1440"
        // RelativeVal="0" StartDelay="300"/>
        cfg.OptionID = EnumConfigOption(atoi(optionNode->first_attribute("OptionID")->value()));
        cfg.AlarmLevel = EnumAlarmLevel(atoi(optionNode->first_attribute("AlarmLevel")->value()));
        cfg.AlarmThreshold = optionNode->first_attribute("AlarmThreshold")->value();
        cfg.StartDelay = atoi(optionNode->first_attribute("StartDelay")->value());
        cfg.EndDelay = atoi(optionNode->first_attribute("EndDelay")->value());

        cfg.Period = atoi(optionNode->first_attribute("Period")->value());
        cfg.AbsoluteVal = optionNode->first_attribute("AbsoluteVal")->value();
        cfg.RelativeVal = optionNode->first_attribute("RelativeVal")->value();

        vecCfg.emplace_back(cfg);
        optionNode = optionNode->next_sibling("Option");
      }
      m_subSPID2StdOption[SPID.substr(0, 8)] = vecCfg;
      signalNode = signalNode->next_sibling("Signal");
    }
    deviceNode = deviceNode->next_sibling("DeviceType");
  }

  return true;
}

bool StdOptionHandler::GetStdOption(const std::string& subSPID, EnumConfigOption option, StdConfigOption& cfg) {
  auto it = m_subSPID2StdOption.find(subSPID);
  if (it != m_subSPID2StdOption.end()) {
    for (auto& stdCfg : it->second) {
      if (stdCfg.OptionID == option) {
        cfg = stdCfg;
        return true;
      }
    }
  }
  return false;
}

}  // namespace xboard
}  // namespace xbrother