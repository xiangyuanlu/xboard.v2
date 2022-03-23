#include <util.h>

unsigned short TwoHexCharToChar(char ch1, char ch2) {
  unsigned short Numb1;
  unsigned short Numb2;

  if (ch1 >= 'A') {
    Numb1 = (toupper(ch1) - '0' - 7) * 16;
  } else if (ch1 == 0x20) {
    Numb1 = 0;
  } else {
    Numb1 = (ch1 - '0') * 16;
  }

  if (ch2 >= 'A') {
    Numb2 = (toupper(ch2) - '0' - 7);
  } else if (ch2 == 0x20) {
    Numb2 = 0;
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

int make_array(const std::string &value, bool b_hex, std::vector<unsigned char> &buf) {
  int start, end, mid;
  unsigned char b_start, b_end;
  mid = value.find('-');
  start = value.find('[') != std::string::npos ? value.find('[') + 1 : 0;
  end = value.find(']') != std::string::npos ? value.find(']') : value.length();
  if ((mid - 2) < start || (mid + 2) >= end) {
    return -1;
  }
  b_start = static_cast<unsigned char>(TwoHexCharToChar(value[start], value[start + 1]));
  b_end = static_cast<unsigned char>(TwoHexCharToChar(value[mid + 1], value[mid + 2]));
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

static char HEX[] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};

char HexTOChar(uint8_t ch) { return HEX[ch & 0x0f]; }

bool Contain(const std::string &src, const std::string &patten) {
  if (src.size() == 0 || patten.size() == 0) {
    return false;
  }
  if (src.find(patten) == std::string::npos) {
    return false;
  }
  return true;
}
