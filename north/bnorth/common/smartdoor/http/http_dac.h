#pragma once

#include "smartdoor/abstract_dac.h"

namespace xbrother {
namespace xboard {

class HttpDac : public AbstractDac {
 public:
  bool GetDacEvents(std::string& response) override;

 private:
  int m_recordIndex;  //当前已获取到的事件索引
  int m_alarmIndex;   //当前已获取到的告警索引
};

}  // namespace xboard
}  // namespace xbrother