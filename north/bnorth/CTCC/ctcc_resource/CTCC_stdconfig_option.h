//标准模板选型文件(xml)
// TODO:优化存储方式或不存储

#include "CTCC_define.h"
#include "resource/resource_editor.h"

namespace xbrother {
namespace xboard {

struct StdConfigOption : public ISpotEditor<SpotAttr> {
 public:
  EnumConfigOption OptionID;  // OptionID

  EnumAlarmLevel AlarmLevel;   //告警级别
  std::string AlarmThreshold;  //告警门限
  int StartDelay;              //告警开始延时(单位:秒)
  int EndDelay;                //告警结束延时(单位:秒)

  int Period;               //存储周期(单位:分钟)
  std::string AbsoluteVal;  //变化绝对阀值
  std::string RelativeVal;  //百分比阀值(单位:%)

  void SetSpot(SpotResource<SpotAttr>& spotResource) final;
};

class StdOptionHandler {
 public:
  static std::string GetSubSPID(const std::string& spid) { return spid.substr(0, 8); }

  bool LoadFile(const std::string& path);

  bool GetStdOption(const std::string& subSPID, EnumConfigOption option, StdConfigOption& stdOption);

 private:
  std::unordered_map<std::string, std::vector<StdConfigOption>> m_subSPID2StdOption;  // SPID前8位作索引
};

}  // namespace xboard
}  // namespace xbrother