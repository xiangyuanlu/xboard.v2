#include "check.h"

#include <util.h>

#include <iostream>

std::unordered_map<std::string, CheckFunc> checkFuncMap;
CheckMapInitializer::CheckMapInitializer() {
  checkFuncMap["crc"] = [](const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf) -> int

  {
    uint16_t i = 0;
    uint16_t j = 0;
    union {
      uint16_t ival;
      uint8_t cval[2];
    } crcal;
    crcal.ival = 0xFFFF;

    while (i < srclen) {
      j = (uint16_t)((src[i] ^ crcal.cval[CPH]) & 0x00FF);
      crcal.cval[CPH] = tbcrch[j] ^ crcal.cval[CPL];
      crcal.cval[CPL] = tbcrcl[j];
      i++;
    }
    buf.resize(2);
    if (bigendian) {
      buf[1] = crcal.cval[CPH];
      buf[0] = crcal.cval[CPL];
    } else {
      buf[0] = crcal.cval[CPH];
      buf[1] = crcal.cval[CPL];
    }
    return 0;
  };

  checkFuncMap["lrc"] = [](const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf) -> int {
    if (srclen % 2 != 0) {
      return -1;
    }
    uint8_t uchSum = 0;
    for (int i = 0; i < srclen; i += 2) {
      uchSum += (uint8_t)TwoHexCharToChar(src[i], src[i + 1]);
    }
    uchSum = 256 - uchSum;
    char pchLRC[3];
    sprintf(pchLRC, "%02X", uchSum);
    buf.resize(2);
    if (!bigendian) {
      buf[0] = pchLRC[1];
      buf[1] = pchLRC[0];
    } else {
      buf[0] = pchLRC[0];
      buf[1] = pchLRC[1];
    }

    return 0;
  };

  checkFuncMap["checksum"] = [](const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf) -> int {
    int sum = 0;
    for (int i = 0; i < srclen; i++) {
      sum += src[i];
    }
    sum = ~(sum % 65536) + 1;
    uint8_t b_byte = (sum & 0xFF00) >> 8;
    uint8_t l_byte = sum & 0xFF;
    buf.resize(4);
    if (!bigendian) {
      buf[2] = (b_byte >> 4) > 9 ? (b_byte >> 4) + 0x37 : (b_byte >> 4) + 0x30;
      buf[3] = (b_byte & 0x0F) > 9 ? (b_byte & 0x0F) + 0x37 : (b_byte & 0x0F) + 0x30;
      buf[0] = (l_byte >> 4) > 9 ? (l_byte >> 4) + 0x37 : (l_byte >> 4) + 0x30;
      buf[1] = (l_byte & 0x0F) > 9 ? (l_byte & 0x0F) + 0x37 : (l_byte & 0x0F) + 0x30;
    } else {
      buf[0] = (b_byte >> 4) > 9 ? (b_byte >> 4) + 0x37 : (b_byte >> 4) + 0x30;
      buf[1] = (b_byte & 0x0F) > 9 ? (b_byte & 0x0F) + 0x37 : (b_byte & 0x0F) + 0x30;
      buf[2] = (l_byte >> 4) > 9 ? (l_byte >> 4) + 0x37 : (l_byte >> 4) + 0x30;
      buf[3] = (l_byte & 0x0F) > 9 ? (l_byte & 0x0F) + 0x37 : (l_byte & 0x0F) + 0x30;
    }

    return 0;
  };

  checkFuncMap["checksumhex"] = [](const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf) -> int {
    int sum = 0;
    if (srclen == 6) {
      for (int i = 0; i < srclen; i++) {
        sum += src[i];
      }
    } else {
      for (int i = 0; i < 4; i++) {
        sum += src[i];
      }
      int c_len = src[4] >> 4;
      int l_len = (src[4] & 3) * 256;
      sum += c_len;
      sum += l_len;
      for (int i = 5; i < srclen; i++) {
        sum += src[i];
      }
    }

    sum = ~(sum % 65536) + 1;
    uint8_t b_byte = (sum & 0xFF00) >> 8;
    uint8_t l_byte = sum & 0xFF;
    buf.resize(2);
    if (!bigendian) {
      buf[1] = b_byte;
      buf[0] = l_byte;
    } else {
      buf[0] = b_byte;
      buf[1] = l_byte;
    }

    return 0;
  };

  checkFuncMap["sum"] = [](const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf) -> int {
    int sum = 0;
    for (int i = 0; i < srclen; i++) {
      sum += src[i];
    }
    uint8_t b_byte = (sum & 0xFF00) >> 8;
    uint8_t l_byte = sum & 0xFF;
    buf.resize(2);
    if (!bigendian) {
      buf[0] = l_byte;
      buf[1] = b_byte;
    } else {
      buf[0] = b_byte;
      buf[1] = l_byte;
    }

    return 0;
  };

  checkFuncMap["sumlen1"] = [](const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf) -> int {
    int sum = 0;
    for (int i = 0; i < srclen; i++) {
      sum += src[i];
    }
    uint8_t l_byte = sum & 0xFF;
    buf.resize(1);
    buf[0] = l_byte;
    return 0;
  };

  checkFuncMap["sm21"] = [](const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf) -> int {
    int sum = 0;
    for (int i = 0; i < srclen; i++) {
      if (src[i] == 0x2C) {
        continue;
      }
      sum += src[i];
    }
    uint8_t b_byte = sum & 0xFF;
    b_byte = ~b_byte;
    buf.resize(2);
    buf[0] = (b_byte >> 4) > 9 ? (b_byte >> 4) + 0x37 : (b_byte >> 4) + 0x30;
    buf[1] = (b_byte & 0x0F) > 9 ? (b_byte & 0x0F) + 0x37 : (b_byte & 0x0F) + 0x30;
    return 0;
  };

  checkFuncMap["crcsc"] = [](const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf) -> int {
    uint16_t crc = 0;
    for (int i = 0; i < srclen; i++) {
      crc = ccitt_table[(crc >> 8 ^ src[i]) & 0xFF] ^ (crc << 8);
    }
    buf.resize(2);
    if (!bigendian) {
      buf[0] = crc & 0xFF;
      buf[1] = (crc & 0xFF00) >> 8;
    } else {
      buf[0] = (crc & 0xFF00) >> 8;
      buf[1] = crc & 0xFF;
    }
    return 0;
  };

  checkFuncMap["sum30"] = [](const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf) -> int {
    int sum = 0;
    for (int i = 0; i < srclen; i++) {
      sum += src[i];
    }
    uint8_t l_byte = sum & 0xFF;
    buf.resize(2);
    buf[0] = (l_byte >> 4) + 0x30;
    buf[1] = (l_byte & 0x0F) + 0x30;
    return 0;
  };

  checkFuncMap["crc16ccitt"] = [](const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf) -> int {
    uint16_t wCRCin = 0x0000;
    uint16_t wCPoly = 0x1021;
    uint8_t wChar = 0;
    while (srclen--) {
      wChar = *(src++);
      InvertUint8(&wChar, &wChar);
      wCRCin ^= (wChar << 8);
      for (int i = 0; i < 8; i++) {
        if (wCRCin & 0x8000) {
          wCRCin = (wCRCin << 1) ^ wCPoly;
        } else {
          wCRCin = wCRCin << 1;
        }
      }
    }
    InvertUint16(&wCRCin, &wCRCin);
    buf.resize(2);
    if (!bigendian) {
      buf[0] = wCRCin & 0xFF;
      buf[1] = (wCRCin & 0xFF00) >> 8;
    } else {
      buf[0] = (wCRCin & 0xFF00) >> 8;
      buf[1] = wCRCin & 0xFF;
    }

    return 0;
  };
  checkFuncMap["crc16ccittfalse"] = [](const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf) -> int {
    uint16_t wCRCin = 0xFFFF;
    uint16_t wCPoly = 0x1021;
    uint8_t wChar = 0;
    while (srclen--) {
      wChar = *(src++);
      wCRCin ^= (wChar << 8);
      for (int i = 0; i < 8; i++) {
        if (wCRCin & 0x8000) {
          wCRCin = (wCRCin << 1) ^ wCPoly;
        } else {
          wCRCin = wCRCin << 1;
        }
      }
    }
    buf.resize(2);
    if (!bigendian) {
      buf[0] = wCRCin & 0xFF;
      buf[1] = (wCRCin & 0xFF00) >> 8;
    } else {
      buf[0] = (wCRCin & 0xFF00) >> 8;
      buf[1] = wCRCin & 0xFF;
    }
    return 0;
  };
  checkFuncMap["crc16xmodem"] = [](const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf) -> int {
    uint16_t wCRCin = 0x0000;
    uint16_t wCPoly = 0x1021;
    uint8_t wChar = 0;
    buf.resize(2);
    while (srclen--) {
      wChar = *(src++);
      wCRCin ^= (wChar << 8);
      for (int i = 0; i < 8; i++) {
        if (wCRCin & 0x8000) {
          wCRCin = (wCRCin << 1) ^ wCPoly;
        } else {
          wCRCin = wCRCin << 1;
        }
      }
    }
    if (!bigendian) {
      buf[0] = wCRCin & 0xFF;
      buf[1] = (wCRCin & 0xFF00) >> 8;
    } else {
      buf[0] = (wCRCin & 0xFF00) >> 8;
      buf[1] = wCRCin & 0xFF;
    }
    return 0;
  };
  checkFuncMap["crc16x25"] = [](const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf) -> int {
    uint16_t wCRCin = 0xFFFF;
    uint16_t wCPoly = 0x1021;
    uint8_t wChar = 0;
    while (srclen--) {
      wChar = *(src++);
      InvertUint8(&wChar, &wChar);
      wCRCin ^= (wChar << 8);
      for (int i = 0; i < 8; i++) {
        if (wCRCin & 0x8000) {
          wCRCin = (wCRCin << 1) ^ wCPoly;
        } else {
          wCRCin = wCRCin << 1;
        }
      }
    }
    InvertUint16(&wCRCin, &wCRCin);
    buf.resize(2);
    if (!bigendian) {
      buf[0] = (wCRCin ^ 0xFFFF) & 0xFF;
      buf[1] = ((wCRCin ^ 0xFFFF) & 0xFF00) >> 8;
    } else {
      buf[0] = ((wCRCin ^ 0xFFFF) & 0xFF00) >> 8;
      buf[1] = (wCRCin ^ 0xFFFF) & 0xFF;
    }
    return 0;
  };
  checkFuncMap["crc16modbus"] = [](const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf) -> int {
    uint16_t wCRCin = 0xFFFF;
    uint16_t wCPoly = 0x8005;
    uint8_t wChar = 0;
    while (srclen--) {
      wChar = *(src++);
      InvertUint8(&wChar, &wChar);
      wCRCin ^= (wChar << 8);
      for (int i = 0; i < 8; i++) {
        if (wCRCin & 0x8000) {
          wCRCin = (wCRCin << 1) ^ wCPoly;
        } else {
          wCRCin = wCRCin << 1;
        }
      }
    }
    InvertUint16(&wCRCin, &wCRCin);
    buf.resize(2);
    if (!bigendian) {
      buf[0] = wCRCin & 0xFF;
      buf[1] = (wCRCin & 0xFF00) >> 8;
    } else {
      buf[0] = (wCRCin & 0xFF00) >> 8;
      buf[1] = wCRCin & 0xFF;
    }

    return 0;
  };
  checkFuncMap["crc16ibm"] = [](const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf) -> int {
    uint16_t wCRCin = 0x0000;
    uint16_t wCPoly = 0x8005;
    uint8_t wChar = 0;
    int iTemp = srclen;
    while (srclen > 0) {
      srclen--;
      wChar = src[iTemp - srclen - 1];
      InvertUint8(&wChar, &wChar);
      wCRCin ^= (wChar << 8);
      for (int i = 0; i < 8; i++) {
        if (wCRCin & 0x8000) {
          wCRCin = (wCRCin << 1) ^ wCPoly;
        } else {
          wCRCin = wCRCin << 1;
        }
      }
    }
    InvertUint16(&wCRCin, &wCRCin);
    buf.resize(2);
    if (!bigendian) {
      buf[0] = wCRCin & 0xFF;
      buf[1] = (wCRCin & 0xFF00) >> 8;
    } else {
      buf[0] = (wCRCin & 0xFF00) >> 8;
      buf[1] = wCRCin & 0xFF;
    }

    return 0;
  };
  checkFuncMap["crc16maxim"] = [](const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf) -> int {
    uint16_t wCRCin = 0x0000;
    uint16_t wCPoly = 0x8005;
    uint8_t wChar = 0;
    while (srclen--) {
      wChar = *(src++);
      InvertUint8(&wChar, &wChar);
      wCRCin ^= (wChar << 8);
      for (int i = 0; i < 8; i++) {
        if (wCRCin & 0x8000) {
          wCRCin = (wCRCin << 1) ^ wCPoly;
        } else {
          wCRCin = wCRCin << 1;
        }
      }
    }
    InvertUint16(&wCRCin, &wCRCin);
    buf.resize(2);
    if (!bigendian) {
      buf[0] = (wCRCin ^ 0xFFFF) & 0xFF;
      buf[1] = ((wCRCin ^ 0xFFFF) & 0xFF00) >> 8;
    } else {
      buf[0] = ((wCRCin ^ 0xFFFF) & 0xFF00) >> 8;
      buf[1] = (wCRCin ^ 0xFFFF) & 0xFF;
    }

    return 0;
  };
  checkFuncMap["crc16usb"] = [](const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf) -> int {
    uint16_t wCRCin = 0xFFFF;
    uint16_t wCPoly = 0x8005;
    uint8_t wChar = 0;
    while (srclen--) {
      wChar = *(src++);
      InvertUint8(&wChar, &wChar);
      wCRCin ^= (wChar << 8);
      for (int i = 0; i < 8; i++) {
        if (wCRCin & 0x8000) {
          wCRCin = (wCRCin << 1) ^ wCPoly;
        } else {
          wCRCin = wCRCin << 1;
        }
      }
    }
    InvertUint16(&wCRCin, &wCRCin);
    buf.resize(2);
    if (!bigendian) {
      buf[0] = (wCRCin ^ 0xFFFF) & 0xFF;
      buf[1] = ((wCRCin ^ 0xFFFF) & 0xFF00) >> 8;
    } else {
      buf[0] = ((wCRCin ^ 0xFFFF) & 0xFF00) >> 8;
      buf[1] = (wCRCin ^ 0xFFFF) & 0xFF;
    }
    return 0;
  };

  //和的补码
  checkFuncMap["sumcomplement"] = [](const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf) -> int {
    int sum = 0;
    for (int i = 0; i < srclen; i++) {
      sum += src[i];
    }
    uint8_t b_byte = (((sum ^ 0xFFFF) + 1) & 0xFF00) >> 8;
    uint8_t l_byte = ((sum ^ 0xFFFF) + 1) & 0xFF;
    buf.resize(2);
    if (!bigendian) {
      buf[0] = l_byte;
      buf[1] = b_byte;
    } else {
      buf[0] = b_byte;
      buf[1] = l_byte;
    }

    return 0;
  };

  //和的取反
  checkFuncMap["sumonescomplement"] = [](const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf) -> int {
    int sum = 0;
    for (int i = 0; i < srclen; i++) {
      sum += src[i];
    }
    uint8_t b_byte = ((sum ^ 0xFFFF) & 0xFF00) >> 8;
    uint8_t l_byte = (sum ^ 0xFFFF) & 0xFF;
    buf.resize(2);
    if (!bigendian) {
      buf[0] = l_byte;
      buf[1] = b_byte;
    } else {
      buf[0] = b_byte;
      buf[1] = l_byte;
    }

    return 0;
  };

  //所有字符ascii求异或
  checkFuncMap["asciixor"] = [](const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf) -> int {
    int result = 0;
    for (int i = 0; i < srclen; i++) {
      result ^= src[i];
    }
    uint8_t b_byte = result & 0xFF;
    buf.resize(2);
    if (!bigendian) {
      buf[1] = (b_byte >> 4) > 9 ? (b_byte >> 4) + 0x37 : (b_byte >> 4) + 0x30;
      buf[0] = (b_byte & 0x0F) > 9 ? (b_byte & 0x0F) + 0x37 : (b_byte & 0x0F) + 0x30;
    } else {
      buf[0] = (b_byte >> 4) > 9 ? (b_byte >> 4) + 0x37 : (b_byte >> 4) + 0x30;
      buf[1] = (b_byte & 0x0F) > 9 ? (b_byte & 0x0F) + 0x37 : (b_byte & 0x0F) + 0x30;
    }

    return 0;
  };
}

CheckMapInitializer CheckMapInitl_;

CheckFunc GetCheckFunc(const std::string &name) {
  try {
    return checkFuncMap.at(name);
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
  }

  return nullptr;
}