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

bool CompressPlugin::Compress(const SpotValue& spot, const CompressRule& rule) {
  bool nextStep{false};
  auto curTime = std::chrono::system_clock::now();
  auto duration =
      std::chrono::duration_cast<std::chrono::seconds>(curTime - m_lastTime);
  int valueInt = atoi(spot.value.c_str());
  int lastVlueInt = atoi(m_lastVaule.c_str());
  if (rule.type == "ratio") {
    // to do 按百分百
    if (abs(valueInt - lastVlueInt) / valueInt >= rule.param &&
        duration.count() >= rule.interval) {
      nextStep = true;
    }
  } else if (rule.type == "value") {
    // to do 按值大小
    if ((valueInt - lastVlueInt) >= rule.param &&
        duration.count() >= rule.interval) {
      nextStep = true;
    }
  }
  m_lastVaule = spot.value;
  m_lastTime = std::chrono::system_clock::now();
  return nextStep;
}

}  // namespace xboard
}  // namespace xbrother
