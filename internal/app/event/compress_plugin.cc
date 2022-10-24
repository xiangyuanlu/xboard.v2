#include "internal/app/event/compress_plugin.h"

namespace xbrother {
namespace xboard {

CompressPlugin::CompressPlugin() {}

CompressPlugin::~CompressPlugin() {}

int CompressPlugin::Init() { return 0; }

int CompressPlugin::Unmarshal(std::string& name) { return 0; }

int CompressPlugin::Process(const SpotValue& spot, const Rules& rules) {
  return Compress(spot, rules.compress);
}

int CompressPlugin::Compress(const SpotValue& spot, const CompressRule& rule) {
  int nextStep{-1};
  auto curTime = std::chrono::system_clock::now();
  auto lastTime = std::chrono::system_clock::now();
  SpotValue lastVaule;
  auto itTime = m_mapLastTime.find(spot.resource_id);
  if (itTime != m_mapLastTime.end()) {
    lastTime = itTime->second;
  }
  auto itValue = m_mapLastVaule.find(spot.resource_id);
  if (itValue != m_mapLastVaule.end()) {
    lastVaule = itValue->second;
  }
  auto duration =
      std::chrono::duration_cast<std::chrono::seconds>(curTime - lastTime);
  int valueInt = atoi(spot.value.c_str());
  int lastVlueInt = atoi(lastVaule.value.c_str());
  if (rule.type == "ratio") {
    // to do 按百分百
    if (abs(valueInt - lastVlueInt) / valueInt >= rule.param &&
        duration.count() >= rule.interval) {
      nextStep = 0;
    }
  } else if (rule.type == "value") {
    // to do 按值大小
    if ((valueInt - lastVlueInt) >= rule.param &&
        duration.count() >= rule.interval) {
      nextStep = 0;
    }
  }

  m_mapLastVaule[spot.resource_id] = spot;
  m_mapLastTime[spot.resource_id] = std::chrono::system_clock::now();
  return nextStep;
}

}  // namespace xboard
}  // namespace xbrother
