#pragma once
#include <map>
#include <string>

namespace xbrother {
class label {
  public:
  constexpr static const char *Label_SHEET_DEVICE_INFO = "设备信息表";
  constexpr static const char *Label_SHEET_READ_SPOT = "测点表_读";
  constexpr static const char *Label_SHEET_WRITE_SPOT = "测点表_写";
  constexpr static const char *Label_SHEET_COMMAND = "命令表";
  constexpr static const char *Label_SHEET_GROUP = "分组表";
  constexpr static const char *Label_ID = "序号";
  constexpr static const char *Label_ProtocolSPointName = "协议测点名称";
  constexpr static const char *Label_SPointName = "标准测点名称";
  constexpr static const char *Label_Transform = "变比(乘法)";
  constexpr static const char *Label_ParseFunc = "解析函数";
  constexpr static const char *Label_TransformFunc = "转换函数";
  constexpr static const char *Label_StateMapp = "状态映射";
  constexpr static const char *Label_FunctionCode = "功能码";
  constexpr static const char *Label_REG_Code = "寄存器号";
  constexpr static const char *Label_REG_Name = "寄存器别名";
  constexpr static const char *Label_Bit_Place = "bit位";
  constexpr static const char *Label_CID1 = "CID1";
  constexpr static const char *Label_CID2 = "CID2";
  constexpr static const char *Label_ByteLength = "字节长度";
  constexpr static const char *Label_BIT = "bit";
  constexpr static const char *Label_CMDINFO = "CMDINFO";
  constexpr static const char *Label_StandardID = "标准化ID";
  constexpr static const char *Label_Units = "单位";
  constexpr static const char *Label_DataType = "数据类型";
  constexpr static const char *Label_IsShow = "是否展示";
  constexpr static const char *Label_Priority = "优先级";
  constexpr static const char *Label_SetSuggest = "设置建议";
  constexpr static const char *Lable_SetRemidder = "设置提示";
  constexpr static const char *Label_OID = "OID";
  constexpr static const char *Label_Flag = "flag";
  constexpr static const char *Lable_ValueType = "值类型";
  constexpr static const char *Label_CommandCode = "命令序号";
  constexpr static const char *Label_TestPointCode = "测点序号";
  constexpr static const char *Label_Field1 = "字段1";
  constexpr static const char *Label_Field2 = "字段2";
  constexpr static const char *Label_Field3 = "字段3";
  constexpr static const char *Label_Field4 = "字段4";
  constexpr static const char *Label_Boundary = "数值边界";
  constexpr static const char *Label_SHEET_SOE_READ_SPOT = "测点表_读-SOE";
  constexpr static const char *Label_SHEET_SOE_COMMAND = "命令表-SOE";
  constexpr static const char *Label_SpotType = "测点类型";
  constexpr static const char *Label_Product_ID = "产品ID";
  constexpr static const char *Label_XBlink_ID = "XBlink物模型ID";
};
}  // namespace xbrother