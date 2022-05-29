#include <memory>

#include "board.h"
#include "iec61850/iec61850model.h"
#include "protocol/iec61850_command.h"

class IEC61850Board : public Board {
 public:
  std::shared_ptr<iec61850model> model;
  // 以下两个map都是读测点的部分
  // 是否要加锁，看后续情况
  // report -> Iec61850 spot
  std::unordered_map<std::string, std::vector<std::shared_ptr<iec61850ReadSpot>>> reportMap_;
  // resourceid -> Iec61850 spot
  std::unordered_map<std::string, std::shared_ptr<iec61850ReadSpot>> spotinfoMap_;
};