#pragma once

#include <variant>
#include <vector>

#include "104frame.h"
#include "iec60870_common.h"

enum DoublePointValue {
  Intermediate = 0,  //中间态
  OFF = 1,           //关闭
  ON = 2,            //开启
  Indeterminate = 3  //不确定
};

int getScaledValue(const std::vector<uint8_t>& encode);

void setScaledValue(std::vector<uint8_t>& encode, int value);

uint64_t CP56Time2aToMsTimestamp(const std::vector<uint8_t>& cp56time2a);

void setCP56Time2aFromMsTimestamp(std::vector<uint8_t>& self, uint64_t timestamp);

int64_t getTimestampMs();

class InformationObject {
 public:
  IEC60870_5_TypeID type;
  int addr;

  virtual ~InformationObject(){};
  virtual std::variant<int64_t, double, std::string> getValue() = 0;
  virtual uint8_t getQuality() = 0;
  //返回io内部时间戳，若无则返回当前时间(ms)
  virtual int64_t getTimestampOfIO();
  void getAddrFromBuff(const CS101_AppLayerParameters& param, const std::vector<uint8_t>& msg, int startIndex);
  void encodeBase(IEC104frame& frame, const CS101_AppLayerParameters& param, bool isSequence);
  virtual bool encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence);
};

/******遥测遥信*******/

class SinglePoint : public InformationObject {
 public:
  bool value;
  QualityDescriptor quality;

 public:
  SinglePoint(){};
  SinglePoint(int ioa, bool value, QualityDescriptor quality);
  std::variant<int64_t, double, std::string> getValue() override;
  void setValue(int value);
  uint8_t getQuality();
  static std::shared_ptr<SinglePoint> creatSinglePoint(const CS101_AppLayerParameters& appLayer,
                                                       const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence);
};

class SinglePointWithCP56Time2a : public InformationObject {
 public:
  std::vector<uint8_t> timestamp;  // 7bytes
  bool value;
  QualityDescriptor quality;

  SinglePointWithCP56Time2a(){};
  SinglePointWithCP56Time2a(int ioa, bool value, QualityDescriptor quality, const std::vector<uint8_t> cp56Time2a);
  std::variant<int64_t, double, std::string> getValue() override;
  uint8_t getQuality();
  void setValue(int value);
  int64_t getTimestampOfIO() override;

  static std::shared_ptr<SinglePointWithCP56Time2a> creatSinglePointWithCP56Time2a(const CS101_AppLayerParameters& appLayer,
                                                                                   const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence);
};

//双点信息
class DoublePoint : public InformationObject {
 public:
  DoublePointValue value;
  QualityDescriptor quality;

 public:
  DoublePoint(){};
  DoublePoint(int ioa, DoublePointValue doubleValue, QualityDescriptor quality);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(int value);
  static std::shared_ptr<DoublePoint> creatDoublePoint(const CS101_AppLayerParameters& appLayer,
                                                       const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence);
};

//步位置信息
class StepPositionInformation : public InformationObject {
 public:
  uint8_t value;
  QualityDescriptor quality;

 public:
  StepPositionInformation(){};
  /*isTransient 是否瞬态 */
  StepPositionInformation(int ioa, int value, bool isTransient, QualityDescriptor quality);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(int value);
  static std::shared_ptr<StepPositionInformation> creatStepPosition(const CS101_AppLayerParameters& appLayer,
                                                                    const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence);
};

class BitString32 : public InformationObject {
 public:
  uint32_t value;
  QualityDescriptor quality;

 public:
  BitString32(){};
  BitString32(int ioa, uint32_t value);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(uint32_t value);

  static std::shared_ptr<BitString32> creatBitString32(const CS101_AppLayerParameters& appLayer,
                                                       const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence);
};

//带状态检出的成组单点信息
class PackedSinglePointWithSCD : public InformationObject {
 public:
  std::vector<uint8_t> scd;  // 4bytes
  QualityDescriptor quality;

 public:
  PackedSinglePointWithSCD(){};
  PackedSinglePointWithSCD(int ioa, const std::vector<uint8_t>& scd, QualityDescriptor quality);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(const std::vector<uint8_t>& scd);
  static std::shared_ptr<PackedSinglePointWithSCD> creatPackedSinglePointWithSCD(const CS101_AppLayerParameters& appLayer,
                                                                                 const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence);
};

class DoublePointWithCP56Time2a : public InformationObject {
 public:
  std::vector<uint8_t> timestamp;  // 7bytes
  DoublePointValue value;
  QualityDescriptor quality;

 public:
  DoublePointWithCP56Time2a(){};
  DoublePointWithCP56Time2a(int ioa, DoublePointValue doubleValue, QualityDescriptor quality, const std::vector<uint8_t>& timestamp);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(int value);
  int64_t getTimestampOfIO() override;
  static std::shared_ptr<DoublePointWithCP56Time2a> creatDoublePointWithCP56Time2a(const CS101_AppLayerParameters& appLayer,
                                                                                   const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence);
};

//测量值，规一化值
class MeasuredValueNormailized : public InformationObject {
 public:
  std::vector<uint8_t> value;  // 2bytes
  QualityDescriptor quality;

 public:
  MeasuredValueNormailized(){};
  MeasuredValueNormailized(int ioa, float value, QualityDescriptor quality);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setFloatValue(float value);
  static std::shared_ptr<MeasuredValueNormailized> creatMeasuredValueNormailized(const CS101_AppLayerParameters& appLayer,
                                                                                 const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence);
};

//测量值，标度化值
class MeasuredValueScaled : public InformationObject {
 public:
  std::vector<uint8_t> value;  // 2bytes
  QualityDescriptor quality;

 public:
  MeasuredValueScaled();
  MeasuredValueScaled(int ioa, int value, QualityDescriptor quality);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(int value);
  static std::shared_ptr<MeasuredValueScaled> creatMeasuredValueScaled(const CS101_AppLayerParameters& appLayer,
                                                                       const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence);
};

//测量值，短浮点数
class MeasuredValueShort : public InformationObject {
 public:
  float value;
  QualityDescriptor quality;

 public:
  MeasuredValueShort(){};
  MeasuredValueShort(int ioa, float value, QualityDescriptor quality);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(float value);
  static std::shared_ptr<MeasuredValueShort> creatMeasuredValueShort(const CS101_AppLayerParameters& appLayer,
                                                                     const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence);
};

//不带品质描述的规一化测量值
class MeasuredValueNormailizedWithoutQuality : public InformationObject {
 public:
  std::vector<uint8_t> value;  // 2bytes

 public:
  MeasuredValueNormailizedWithoutQuality(){};
  MeasuredValueNormailizedWithoutQuality(int ioa, float value);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setFloatValue(float value);
  static std::shared_ptr<MeasuredValueNormailizedWithoutQuality> creatMeasuredValueNormailizedWithoutQuality(const CS101_AppLayerParameters& appLayer,
                                                                                                             const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence);
};

//带时标CP56Time2a的步位置信息
class StepPositionWithCP56Time2a : public InformationObject {
 public:
  uint8_t value;
  QualityDescriptor quality;
  std::vector<uint8_t> timestamp;  // 7bytes

 public:
  StepPositionWithCP56Time2a(){};
  StepPositionWithCP56Time2a(int ioa, int value, bool isTransient, QualityDescriptor quality, const std::vector<uint8_t>& timestamp);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(int value);
  int64_t getTimestampOfIO() override;
  static std::shared_ptr<StepPositionWithCP56Time2a> creatStepPositionWithCP56Time2a(const CS101_AppLayerParameters& appLayer,
                                                                                     const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence);
};

//带时标CP56Time2a的32位bit串
class BitString32WithCP56Time2a : public InformationObject {
 public:
  uint32_t value;
  QualityDescriptor quality;
  std::vector<uint8_t> timestamp;  // 7bytes

 public:
  BitString32WithCP56Time2a(){};
  BitString32WithCP56Time2a(int ioa, uint32_t value, const std::vector<uint8_t>& timestamp);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(int value);
  int64_t getTimestampOfIO() override;

  static std::shared_ptr<BitString32WithCP56Time2a> creatBitString32WithCP56Time2a(const CS101_AppLayerParameters& appLayer,
                                                                                   const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence);
};

//带时标CP56Time2a的规一化测量值
class MeasuredValueNormailizedWithCP56Time2a : public InformationObject {
 public:
  std::vector<uint8_t> value;  // 2bytes
  QualityDescriptor quality;
  std::vector<uint8_t> timestamp;  // 7bytes

 public:
  MeasuredValueNormailizedWithCP56Time2a(){};
  MeasuredValueNormailizedWithCP56Time2a(int ioa, float value, QualityDescriptor quality, const std::vector<uint8_t>& timestamp);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setFloatValue(float value);
  int64_t getTimestampOfIO() override;

  static std::shared_ptr<MeasuredValueNormailizedWithCP56Time2a> creatMeasuredValueNormailizedWithCP56Time2a(const CS101_AppLayerParameters& appLayer,
                                                                                                             const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence);
};

//带时标CP56Time2a的标度化测量值
class MeasuredValueScaledWithCP56Time2a : public InformationObject {
 public:
  std::vector<uint8_t> value;  // 2bytes
  QualityDescriptor quality;
  std::vector<uint8_t> timestamp;  // 7bytes

 public:
  MeasuredValueScaledWithCP56Time2a(){};
  MeasuredValueScaledWithCP56Time2a(int ioa, int value, QualityDescriptor quality, const std::vector<uint8_t>& timestamp);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(int value);
  int64_t getTimestampOfIO() override;

  static std::shared_ptr<MeasuredValueScaledWithCP56Time2a> creatMeasuredValueScaledWithCP56Time2a(
      const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence);
};

//带时标CP56Time2a的短浮点数测量值
class MeasuredValueShortWithCP52Time2a : public InformationObject {
 public:
  float value;
  QualityDescriptor quality;
  std::vector<uint8_t> timestamp;  // 7bytes

 public:
  MeasuredValueShortWithCP52Time2a(){};
  MeasuredValueShortWithCP52Time2a(int ioa, float value, QualityDescriptor quality, const std::vector<uint8_t>& timestamp);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(float value);
  int64_t getTimestampOfIO() override;

  static std::shared_ptr<MeasuredValueShortWithCP52Time2a> creatMeasuredValueShortWithCP52Time2a(
      const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence);
};

/******事件*******/

//带时标CP56Time2a的继电保护装置事件
class EventOfProtectionEquipmentWithCP52Time2a : public InformationObject {
 public:
  std::vector<uint8_t> timestampCP56;  // 7bytes
  std::vector<uint8_t> timestampCP16;  // 2bytes
  uint8_t value;

 public:
  EventOfProtectionEquipmentWithCP52Time2a(){};
  EventOfProtectionEquipmentWithCP52Time2a(int ioa, uint8_t singleEvent, const std::vector<uint8_t>& timecp16, const std::vector<uint8_t>& timecp56);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(int value);
  int64_t getTimestampOfIO() override;

  static std::shared_ptr<EventOfProtectionEquipmentWithCP52Time2a> creatEventOfProtectionEquipmentWithCP52Time2a(
      const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence);
};

//带时标CP56Time2a的继电保护装置成组启动事件
class PackedEventOfProtectionEquipmentWithCP52Time2a : public InformationObject {
 public:
  std::vector<uint8_t> timestampCP56;  // 7bytes
  std::vector<uint8_t> timestampCP16;  // 2bytes
  QualityDescriptor quality;
  uint8_t value;

 public:
  PackedEventOfProtectionEquipmentWithCP52Time2a(){};
  PackedEventOfProtectionEquipmentWithCP52Time2a(int ioa, uint8_t event, QualityDescriptor quality,
                                                 const std::vector<uint8_t>& timecp16, const std::vector<uint8_t>& timecp56);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(int value);
  int64_t getTimestampOfIO() override;

  static std::shared_ptr<PackedEventOfProtectionEquipmentWithCP52Time2a> creatPackedEventOfProtectionEquipmentWithCP52Time2a(
      const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence);
};

//带时标CP56Time2a的继电保护装置成组出口信息
class PackedOutputCircuitInfoWithCP52Time2a : public InformationObject {
 public:
  std::vector<uint8_t> timestampCP56;  // 7bytes
  std::vector<uint8_t> timestampCP16;  // 2bytes
  QualityDescriptor quality;
  uint8_t value;

 public:
  PackedOutputCircuitInfoWithCP52Time2a(){};
  PackedOutputCircuitInfoWithCP52Time2a(int ioa, uint8_t event, QualityDescriptor quality,
                                        const std::vector<uint8_t>& timecp16, const std::vector<uint8_t>& timecp56);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(int value);
  int64_t getTimestampOfIO() override;

  static std::shared_ptr<PackedOutputCircuitInfoWithCP52Time2a> creatPackedOutputCircuitInfoWithCP52Time2a(
      const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence);
};

/******遥脉*******/

//累积量
class IntegratedTotals : public InformationObject {
 public:
  std::vector<uint8_t> value;  // 5bytes

 public:
  IntegratedTotals(){};
  IntegratedTotals(int ioa, const std::vector<uint8_t>& value);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(const std::vector<uint8_t>& value);
  static std::shared_ptr<IntegratedTotals> creatIntegratedTotals(
      const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence);
};

//带时标CP56Time2a的累积量
class IntegratedTotalsWithCP56Time2a : public InformationObject {
 public:
  std::vector<uint8_t> value;      // 5bytes
  std::vector<uint8_t> timestamp;  // 7bytes

 public:
  IntegratedTotalsWithCP56Time2a(){};
  IntegratedTotalsWithCP56Time2a(int ioa, const std::vector<uint8_t>& value, const std::vector<uint8_t>& timestamp);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(const std::vector<uint8_t>& value);
  int64_t getTimestampOfIO() override;

  static std::shared_ptr<IntegratedTotalsWithCP56Time2a> creatIntegratedTotalsWithCP56Time2a(
      const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence);
};

/******遥控*******/

//单点命令
class SingleCommand : public InformationObject {
 public:
  uint8_t value;

 public:
  SingleCommand(){};
  /*
   *ioa 数据地址
   *command 单点命令
   *isSelect true为选择命令，false为执行命令
   *qu 参数限定符，(0=无附加意义，1=短脉冲，2=长脉冲，3=持续输出)
   */
  SingleCommand(int ioa, bool command, bool isSelect, int qu);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(bool value);

  bool encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence);
  static std::shared_ptr<SingleCommand> creatSingleCommand(
      const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex);
};

//双点命令
class DoubleCommand : public InformationObject {
 public:
  uint8_t value;

 public:
  DoubleCommand(){};
  /*
   *ioa 数据地址
   *command 双点命令
   *isSelect true为选择命令，false为执行命令
   *qu 参数限定符，(0=无附加意义，1=短脉冲，2=长脉冲，3=持续输出)
   */
  DoubleCommand(int ioa, int command, bool isSelect, int qu);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(int value);
  static std::shared_ptr<DoubleCommand> creatDoubleCommand(
      const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex);
  bool encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence);
};

//带时标CP52Time2a单点命令
class SingleCommandWithCP52Time2a : public InformationObject {
 public:
  uint8_t value;
  std::vector<uint8_t> timestamp;  // 7bytes

 public:
  SingleCommandWithCP52Time2a(){};
  /*
   *ioa 数据地址
   *command 单点命令
   *isSelect true为选择命令，false为执行命令
   *qu 参数限定符，(0=无附加意义，1=短脉冲，2=长脉冲，3=持续输出)
   */
  SingleCommandWithCP52Time2a(int ioa, bool command, bool isSelect, int qu, const std::vector<uint8_t>& timestamp);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(int value);
  int64_t getTimestampOfIO() override;

  static std::shared_ptr<SingleCommandWithCP52Time2a> creatSingleCommandWithCP52Time2a(
      const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex);
  bool encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence);
};

//带时标CP52Time2a的双点命令
class DoubleCommandWithCP52Time2a : public InformationObject {
 public:
  uint8_t value;
  std::vector<uint8_t> timestamp;  // 7bytes

 public:
  DoubleCommandWithCP52Time2a(){};
  /*
   *ioa 数据地址
   *command 双点命令
   *isSelect true为选择命令，false为执行命令
   *qu 参数限定符，(0=无附加意义，1=短脉冲，2=长脉冲，3=持续输出)
   */
  DoubleCommandWithCP52Time2a(int ioa, int command, bool isSelect, int qu, const std::vector<uint8_t>& timestamp);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(int value);
  int64_t getTimestampOfIO() override;

  static std::shared_ptr<DoubleCommandWithCP52Time2a> creatDoubleCommandWithCP52Time2a(
      const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex);
  bool encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence);
};

/******遥调*******/

//升降命令
class StepCommand : public InformationObject {
 public:
  uint8_t value;

 public:
  StepCommand(){};
  /*
   *ioa 数据地址
   *command 升降命令，0=无效0，1=更低，2=更高，3=无效3
   *isSelect true为选择命令，false为执行命令
   *qu 参数限定符，(0=无附加意义，1=短脉冲，2=长脉冲，3=持续输出)
   */
  StepCommand(int ioa, int command, bool isSelect, int qu);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(int value);
  static std::shared_ptr<StepCommand> creatStepCommand(
      const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex);
  bool encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence);
};

//带时标CP56time2a的升降命令
class StepCommandWithCP52Time2a : public InformationObject {
 public:
  uint8_t value;
  std::vector<uint8_t> timestamp;  // 7bytes

 public:
  StepCommandWithCP52Time2a(){};
  /*
   *ioa 数据地址
   *command 升降命令，0=无效0，1=更低，2=更高，3=无效3
   *isSelect true为选择命令，false为执行命令
   *qu 参数限定符，(0=无附加意义，1=短脉冲，2=长脉冲，3=持续输出)
   */
  StepCommandWithCP52Time2a(int ioa, int command, bool isSelect, int qu, const std::vector<uint8_t>& timestamp);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(int value);
  int64_t getTimestampOfIO() override;

  static std::shared_ptr<StepCommandWithCP52Time2a> creatStepCommandWithCP52Time2a(
      const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex);
  bool encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence);
};

/******遥设*******/

//设点命令,规一化值
class SetpointCommandNormalized : public InformationObject {
 public:
  std::vector<uint8_t> value;  // 2bytes
  uint8_t quality;

 public:
  SetpointCommandNormalized(){};
  /*
   *ioa 数据地址
   *value 设置的规一化值，-1～1
   *isSelect true=选择控制，false=执行控制
   *quality 命令品质
   */
  SetpointCommandNormalized(int ioa, float value, bool isSelect, int quality);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(float value);
  static std::shared_ptr<SetpointCommandNormalized> creatSetpointCommandNormalized(
      const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex);
  bool encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence);
};

//设点命令,标度化值
class SetpointCommandScaled : public InformationObject {
 public:
  std::vector<uint8_t> value;  // 2bytes
  uint8_t quality;

 public:
  SetpointCommandScaled(){};
  /*
   *ioa 数据地址
   *value 设置的标度化值，-32.768～32.767
   *isSelect true=选择控制，false=执行控制
   *quality 命令品质，0=标准，1～127=保留段
   */
  SetpointCommandScaled(int ioa, int value, bool isSelect, int quality);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(int value);
  static std::shared_ptr<SetpointCommandScaled> creatSetpointCommandScaled(
      const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex);
  bool encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence);
};

//设点命令,短浮点数
class SetpointCommandShort : public InformationObject {
 public:
  float value;
  uint8_t quality;

 public:
  SetpointCommandShort(){};
  SetpointCommandShort(int ioa, float value, bool isSelect, int quality);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(float value);
  static std::shared_ptr<SetpointCommandShort> creatSetpointCommandShort(
      const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex);
  bool encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence);
};

//设点命令,32位bit串
class Bitstring32Command : public InformationObject {
 public:
  uint32_t value;

 public:
  Bitstring32Command(){};
  Bitstring32Command(int ioa, uint32_t value);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(int value);
  static std::shared_ptr<Bitstring32Command> creatBitstring32Command(
      const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex);
  bool encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence);
};

//带时标CP52Time2a的设点命令,规一化值
class SetpointCommandNormalizedWithCP56Time2a : public InformationObject {
 public:
  std::vector<uint8_t> timestamp;  // 7bytes
  std::vector<uint8_t> value;      // 2bytes
  uint8_t quality;

 public:
  SetpointCommandNormalizedWithCP56Time2a(){};
  /*
   *ioa 数据地址
   *value 设置的规一化值，-1～1
   *isSelect true=选择控制，false=执行控制
   *quality 命令品质
   */
  SetpointCommandNormalizedWithCP56Time2a(int ioa, float value, bool isSelect, int quality, const std::vector<uint8_t>& timestamp);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(float value);
  int64_t getTimestampOfIO() override;

  static std::shared_ptr<SetpointCommandNormalizedWithCP56Time2a> creatSetpointCommandNormalizedWithCP56Time2a(
      const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex);
  bool encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence);
};

//带时标CP52Time2a的设点命令,标度化值
class SetpointCommandScaledWithCP56Time2a : public InformationObject {
 public:
  std::vector<uint8_t> timestamp;  // 7bytes
  std::vector<uint8_t> value;      // 2bytes
  uint8_t quality;

 public:
  SetpointCommandScaledWithCP56Time2a(){};
  /*
   *ioa 数据地址
   *value 设置的标度化值，-32.768～32.767
   *isSelect true=选择控制，false=执行控制
   *quality 命令品质，0=标准，1～127=保留段
   */
  SetpointCommandScaledWithCP56Time2a(int ioa, int value, bool isSelect, int qualit, const std::vector<uint8_t>& timestamp);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  static std::shared_ptr<SetpointCommandScaledWithCP56Time2a> creatSetpointCommandScaledWithCP56Time2a(
      const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex);
  void setValue(int value);
  int64_t getTimestampOfIO() override;

  bool encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence);
};

//带时标CP52Time2a的设点命令,短浮点数
class SetpointCommandShortWithCP56Time2a : public InformationObject {
 public:
  std::vector<uint8_t> timestamp;  // 7bytes
  float value;
  uint8_t quality;

 public:
  SetpointCommandShortWithCP56Time2a(){};
  SetpointCommandShortWithCP56Time2a(int ioa, float value, bool isSelect, int quality, const std::vector<uint8_t>& timestamp);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(float value);
  int64_t getTimestampOfIO() override;

  static std::shared_ptr<SetpointCommandShortWithCP56Time2a> creatSetpointCommandShortWithCP56Time2a(
      const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex);
  bool encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence);
};

//带时标CP52Time2a的设点命令,32位bit串
class Bitstring32CommandWithCP56Time2a : public InformationObject {
 public:
  std::vector<uint8_t> timestamp;  // 7bytes
  uint32_t value;

 public:
  Bitstring32CommandWithCP56Time2a(){};
  Bitstring32CommandWithCP56Time2a(int ioa, uint32_t value, const std::vector<uint8_t>& timestamp);
  std::variant<int64_t, double, std::string> getValue();
  uint8_t getQuality();
  void setValue(uint32_t value);
  int64_t getTimestampOfIO() override;

  static std::shared_ptr<Bitstring32CommandWithCP56Time2a> creatBitstring32CommandWithCP56Time2a(
      const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex);
  bool encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence);
};
