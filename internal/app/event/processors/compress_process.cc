#include "internal/app/event/processors/compress_process.h"

#include <nlohmann/json.hpp>

namespace xbrother {
namespace xboard {

CompressProcess::CompressProcess() {}

CompressProcess::~CompressProcess() {}

int CompressProcess::Init() { return 0; }

int CompressProcess::Unmarshal(const std::string& rule) {
  if (rule.empty()) return -1;
  nlohmann::json ruleJS;
  ruleJS = nlohmann::json::parse(rule);
  m_compressRule.enable = true;
  m_compressRule.type = ruleJS["mode"].get<std::string>();
  m_compressRule.param = ruleJS["value"].get<float>();
  m_compressRule.interval = ruleJS["interval"].get<int>();

  /***********test************/
  /*m_compressRule.type = "value";
  m_compressRule.enable = true;
  m_compressRule.param = 1000.f;
  m_compressRule.interval = 60;*/
  /***********test************/
  return 0;
}

int CompressProcess::Process(const SpotValue& spot) {
  if (spot.value.empty()) return RETURN_PASS;
  int nextStep{RETURN_NEXT};
  auto curTime = std::chrono::system_clock::now();
  auto duration =
      std::chrono::duration_cast<std::chrono::seconds>(curTime - m_lastTime);
  auto valueFloat = atoi(spot.value.c_str());
  if (valueFloat <= 0.f) return RETURN_PASS;
  int lastVlueInt = atoi(m_lastVaule.value.c_str());
  if (m_compressRule.type == "ratio") {
    // to do 按百分百
    if (abs(valueFloat - lastVlueInt) / valueFloat >= m_compressRule.param &&
        duration.count() <= m_compressRule.interval) {
      nextStep = RETURN_PASS;
    }
  } else if (m_compressRule.type == "value") {
    // to do 按值大小
    if ((valueFloat - lastVlueInt) >= m_compressRule.param &&
        duration.count() <= m_compressRule.interval) {
      nextStep = RETURN_PASS;
    }
  }

  m_lastVaule = spot;
  m_lastTime = std::chrono::system_clock::now();
  return nextStep;
}

}  // namespace xboard
}  // namespace xbrother
