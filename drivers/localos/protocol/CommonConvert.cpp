
#include "CommonConvert.h"

//双字节转SHORT
ushort Char2ToUShort(uint8_t low, uint8_t high) {
  CHAR2 ch2;
  ch2.cz[0] = low;
  ch2.cz[1] = high;
  return ch2.un;
}
//双字节转无符号SHORT
short Char2ToShort(uint8_t low, uint8_t high) {
  CHAR2 ch2;
  ch2.cz[0] = low;
  ch2.cz[1] = high;
  return ch2.sn;
}
//四字节转浮点数
float Char4ToFloat(uint8_t ch0, uint8_t ch1, uint8_t ch2, uint8_t ch3) {
  CHAR4 ch4;
  ch4.cz[0] = ch0;
  ch4.cz[1] = ch1;
  ch4.cz[2] = ch2;
  ch4.cz[3] = ch3;
  return ch4.fa;
}

//字节数组转HEX字符串
std::string HexArray2String(std::vector<uint8_t> charVec) {
  char HexChar[] = {'0', '1', '2', '3', '4', '5', '6', '7',
                    '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};

  std::string strBuf = "";
  for (std::size_t i = 0; i < charVec.size(); i++) {
    uint8_t b = 0x0F & (charVec[i] >> 4);
    char ch = HexChar[b];
    strBuf.append(1, ch);
    b = 0x0F & charVec[i];
    ch = HexChar[b];
    strBuf.append(1, ch);
    strBuf.append(" ");
  }
  return strBuf;
}

std::string TrimLeft(std::string strBuf) {
  return strBuf.erase(0, strBuf.find_first_not_of(" "));
}

std::string TrimRight(std::string strBuf) {
  return strBuf.erase(strBuf.find_last_not_of(" ") + 1);
}

std::string Trim(std::string strBuf) {
  strBuf = TrimLeft(strBuf);
  strBuf = TrimRight(strBuf);
  return strBuf;
}

void StrSplit(std::string strBuf, std::string anyStr,
              std::vector<std::string> &strVec) {
  std::string strTmp = strBuf;
  while (true) {
    int iPos = strTmp.find(anyStr);
    if (iPos < 0) {
      strVec.push_back(Trim(strTmp));
      return;
    }
    std::string buf = strTmp.substr(0, iPos);
    strVec.push_back(Trim(buf));
    strTmp = strTmp.substr(iPos + anyStr.length());
  }
}

//};
