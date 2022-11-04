#include "internal/app/event/compress_plugin.h"

#include <nlohmann/json.hpp>

namespace xbrother {
namespace xboard {

CompressPlugin::CompressPlugin() {}

CompressPlugin::~CompressPlugin() {}

int CompressPlugin::Init() { return 0; }

int CompressPlugin::Unmarshal(const std::string& rule) {
  if (rule.empty()) return -1;
  nlohmann::json ruleJS;
  ruleJS = nlohmann::json::parse(rule);
  m_compressRule.enable = true;
  m_compressRule.type = ruleJS["mode"].get<std::string>();
  m_compressRule.param = ruleJS["value"].get<float>();
  m_compressRule.interval = ruleJS["interval"].get<int>();
  return 0;
}

int CompressPlugin::Process(const SpotValue& spot) {
  int nextStep{RETURN_PASS};
  auto curTime = std::chrono::system_clock::now();
  auto lastTime = std::chrono::system_clock::now();
  SpotValue lastVaule;
  auto itTime = m_lastTime;
  auto itValue = m_lastVaule;
  auto duration =
      std::chrono::duration_cast<std::chrono::seconds>(curTime - lastTime);
  int valueInt = atoi(spot.value.c_str());
  int lastVlueInt = atoi(lastVaule.value.c_str());
  if (m_compressRule.type == "ratio") {
    // to do 按百分百
    if (abs(valueInt - lastVlueInt) / valueInt >= m_compressRule.param &&
        duration.count() >= m_compressRule.interval) {
      nextStep = RETURN_NEXT;
    }
  } else if (m_compressRule.type == "value") {
    // to do 按值大小
    if ((valueInt - lastVlueInt) >= m_compressRule.param &&
        duration.count() >= m_compressRule.interval) {
      nextStep = RETURN_NEXT;
    }
  }

  m_lastVaule = spot;
  m_lastTime = std::chrono::system_clock::now();
  return nextStep;
}

void CompressPlugin::SetRule(const CompressRule& rule) {
  m_compressRule = rule;
}

}  // namespace xboard
}  // namespace xbrother
