#include "HNEP_stdconfig_option.h"

#include "pkg/error/error_code.h"
#include "pkg/util/file/file.h"
#include "pkg/util/log/log.h"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml.hpp"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml_print.hpp"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml_utils.hpp"

namespace xbrother {
namespace xboard {

int StdOptionMgr::LoadStdFile(const std::string& path) {
  if (!xbrother::util::FileExist(path)) return PARAMS_ERROR;
  rapidxml::file xmlFile(path.c_str());
  rapidxml::xml_document<> doc;
  doc.parse<0>(xmlFile.data());
  auto root = doc.first_node("StdSPConfigOptionDic");
  auto deviceListNode = root->first_node("DeviceTypeList");
  auto deviceNode = deviceListNode->first_node("DeviceType");
  while (deviceNode) {
    auto signalNode = deviceNode->first_node("Signal");
    while (signalNode) {
      std::string SPID = signalNode->first_attribute("SPID")->value();
      std::string SPName = signalNode->first_attribute("SPName")->value();
      if (SPID.size() < 8) continue;
      VecStdConfig vecCfg;
      auto OptionListNode = signalNode->first_node("OptionList");
      auto optionNode = OptionListNode->first_node("Option");

      while (optionNode) {
        StdConfigOption cfg;
        //<Option AbsoluteVal="0" AlarmLevel="3" AlarmThreshold="0.00000" EndDelay="300" OptionID="1" Period="1440"
        // RelativeVal="0" StartDelay="300"/>
        cfg.absoluteVal = optionNode->first_attribute("AbsoluteVal")->value();
        cfg.alarmLevel = optionNode->first_attribute("AlarmLevel")->value();
        cfg.alarmThreshold = optionNode->first_attribute("AlarmThreshold")->value();
        cfg.endDelay = optionNode->first_attribute("EndDelay")->value();
        cfg.optionID = optionNode->first_attribute("OptionID")->value();
        cfg.period = optionNode->first_attribute("Period")->value();
        cfg.relativeVal = optionNode->first_attribute("RelativeVal")->value();
        cfg.startDelay = optionNode->first_attribute("StartDelay")->value();
        vecCfg.push_back(cfg);
        optionNode = optionNode->next_sibling("Option");
      }
      m_mapStdConfig[SPID.substr(0, 8)] = vecCfg;
      signalNode = signalNode->next_sibling("Signal");
    }
    deviceNode = deviceNode->next_sibling("DeviceType");
  }

  return SUCCESS_X;
}
bool StdOptionMgr::GetStdConfig(const std::string& spid, int option, StdConfigOption& cfg) {
  auto it = m_mapStdConfig.find(spid);
  if (it != m_mapStdConfig.end()) {
    for (auto& stdCfg : it->second) {
      if (atoi(stdCfg.optionID.c_str()) == option) {
        cfg = stdCfg;
        return true;
      }
    }
  }
  return false;
}

}  // namespace xboard
}  // namespace xbrother