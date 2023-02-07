#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

// namespace xbrother {

union CHAR4 {
  char cz[4];
  float fa;
  uint un;
  int sn;
};

union CHAR2 {
  int16_t sn;
  uint16_t un;
  char cz[2];
};

// class CommonConvert {
//  public:
//双字节转SHORT
ushort Char2ToUShort(uint8_t low, uint8_t high);
//双字节转无符号SHORT
short Char2ToShort(uint8_t low, uint8_t high);
//四字节转浮点数
float Char4ToFloat(uint8_t ch0, uint8_t ch1, uint8_t ch2, uint8_t ch3);

//字节数组转HEX字符串
std::string HexArray2String(std::vector<uint8_t> charVec);
//};
void StrSplit(std::string strBuf, std::string anyStr,
              std::vector<std::string> &strVec);
std::string TrimLeft(std::string strBuf);
std::string TrimRight(std::string strBuf);
std::string Trim(std::string strBuf);

//}  // namespace xbrother