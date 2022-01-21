#include <util.h>

unsigned short TwoHexCharToChar(char ch1, char ch2) {
  unsigned short Numb1;
  unsigned short Numb2;

  if (ch1 >= 'A') {
    Numb1 = (toupper(ch1) - '0' - 7) * 16;
  } else {
    Numb1 = (ch1 - '0') * 16;
  }

  if (ch2 >= 'A') {
    Numb2 = (toupper(ch2) - '0' - 7);
  } else {
    Numb2 = (ch2 - '0');
  }

  return (Numb1 + Numb2);
}

/**
**************************************************************************************************
* @Brief    Single byte data inversion
* @Param
*            @DesBuf: destination buffer
*            @SrcBuf: source buffer
* @RetVal    None
* @Note      (MSB)0101_0101 ---> 1010_1010(LSB)
**************************************************************************************************
*/
void InvertUint8(unsigned char *DesBuf, unsigned char *SrcBuf) {
  int i;
  unsigned char temp = 0;
  for (i = 0; i < 8; i++) {
    if (SrcBuf[0] & (1 << i)) {
      temp |= 1 << (7 - i);
    }
  }
  DesBuf[0] = temp;
}
/**
**************************************************************************************************
* @Brief    double byte data inversion
* @Param
*            @DesBuf: destination buffer
*            @SrcBuf: source buffer
* @RetVal    None
* @Note      (MSB)0101_0101_1010_1010 ---> 0101_0101_1010_1010(LSB)
**************************************************************************************************
*/
void InvertUint16(unsigned short *DesBuf, unsigned short *SrcBuf) {
  int i;
  unsigned short temp = 0;
  for (i = 0; i < 16; i++) {
    if (SrcBuf[0] & (1 << i)) {
      temp |= 1 << (15 - i);
    }
  }
  DesBuf[0] = temp;
}

int make_array(const std::string &value, bool b_hex,
               std::vector<unsigned char> &buf) {
  int start, end, mid;
  unsigned char b_start, b_end;
  mid = value.find('-');
  start = value.find('[') != std::string::npos ? value.find('[') + 1 : 0;
  end = value.find(']') != std::string::npos ? value.find(']') : value.length();
  if ((mid - 2) < start || (mid + 2) >= end) {
    return -1;
  }
  b_start = static_cast<unsigned char>(
      TwoHexCharToChar(value[start], value[start + 1]));
  b_end = static_cast<unsigned char>(
      TwoHexCharToChar(value[mid + 1], value[mid + 2]));
  if (b_start > b_end) {
    return -1;
  }
  buf.reserve(b_end - b_start + 1);
  for (unsigned char b = b_start; b <= b_end; b++) {
    buf.push_back(b);
  }
  return 0;
}

int Asciival(int val) {
  if (0 <= val && val <= 9) {
    val = val + '0';
  } else {
    val = val + '7';
  }
  return val;
}

char HexTOChar(uint8_t ch) {
  char Nub;
  if (ch >= 10) {
    Nub = toupper(ch + '0' + 7);
  } else {
    Nub = toupper(ch + '0');
  }
  return Nub;
}

bool Contain(const std::string &src, const std::string &patten) {
  if (src.size() == 0 || patten.size() == 0) {
    return false;
  }
  if (src.find(patten) == std::string::npos) {
    return false;
  }
  return true;
}

std::vector<std::string> Split(const std::string &str,
                               const std::string &pattern, int n) {
  std::vector<std::string> resultVec;
  if (str.size() == 0) {
    return resultVec;
  }
  //方便截取最后一段数据
  std::string strs = str;

  size_t offset = strs.find(pattern);
  if (!Contain(str, pattern)) {
    return resultVec;
  }
  int i = 0;
  while (offset != std::string::npos) {
    //匹配到，则将位置之前的数据全部推入数组，如：src:123abc123，patten:abc，则将123推入数组
    if (offset != 0) {
      std::string x = strs.substr(0, offset);
      resultVec.push_back(x);
      i++;
      if (n > 0 && i == n) {
        resultVec.push_back(strs.substr(offset + pattern.size(), strs.size()));
        break;
      }

      //去掉拿掉的数据 以及 匹配到字段，继续寻找剩余数据
      strs = strs.substr(offset, strs.size());
      offset = strs.find(pattern);
    } else {
      // src头就被匹配到，则去掉匹配头
      strs = strs.substr(pattern.size(), strs.size());

      //继续寻找剩余数据是否会被匹配到
      offset = strs.find(pattern);
      //若找不到，则将剩余数据推入数组
      if (offset == std::string::npos && strs.size() > 0) {
        resultVec.push_back(strs);
      }
    }
  }

  return resultVec;
}

std::string Replace(const std::string &srcStr, const std::string &srcPattern,
                    const std::string &destPatten) {
  if (srcStr.size() == 0 || srcPattern.size() == 0 || destPatten.size() == 0) {
    return srcStr;
  }
  if (!Contain(srcStr, srcPattern)) {
    return srcStr;
  }
  std::vector<std::string> results = Split(srcStr, srcPattern, 0);
  std::string destStr = results[0];
  for (int idx = 1; idx < results.size(); idx++) {
    destStr += destPatten + results[idx];
  }
  return destStr;
}

void SplitStringToMap(const std::string &src, char first, char second,
                      std::map<std::string, std::string> &kv) {
  std::vector<std::string> split_first, split_second;
  std::string fStr(1, first);
  std::string sStr(1, second);
  split_first = Split(src, fStr, -1);
  for (auto &i : split_first) {
    if (!split_second.empty()) {
      split_second.erase(split_second.begin(), split_second.end());
    }
    split_second = Split(i, sStr, -1);
    if (split_second.size() == 1) {
      kv[i] = split_second[0];
    } else if (split_second.size() == 2) {
      kv[split_second[0]] = split_second[1];
    }
  }
}