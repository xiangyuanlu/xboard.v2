#include "check.h"

#include <util.h>

#include <iostream>
namespace drivers {
namespace check {
#define IBMCRC(crc, byte) (((crc) >> 8) ^ ibmTabel[((crc) ^ (unsigned int)(byte)) & 0XFF])
static const uint16_t ibmTabel[256] = {

    0X0000, 0XC0C1, 0XC181, 0X0140, 0XC301,
    0X03C0, 0X0280, 0XC241,

    0XC601, 0X06C0, 0X0780, 0XC741, 0X0500,
    0XC5C1, 0XC481, 0X0440,

    0XCC01, 0X0CC0, 0X0D80, 0XCD41, 0X0F00,
    0XCFC1, 0XCE81, 0X0E40,

    0X0A00, 0XCAC1, 0XCB81, 0X0B40, 0XC901,
    0X09C0, 0X0880, 0XC841,

    0XD801, 0X18C0, 0X1980, 0XD941, 0X1B00,
    0XDBC1, 0XDA81, 0X1A40,

    0X1E00, 0XDEC1, 0XDF81, 0X1F40, 0XDD01,
    0X1DC0, 0X1C80, 0XDC41,

    0X1400, 0XD4C1, 0XD581, 0X1540, 0XD701,
    0X17C0, 0X1680, 0XD641,

    0XD201, 0X12C0, 0X1380, 0XD341, 0X1100,
    0XD1C1, 0XD081, 0X1040,

    0XF001, 0X30C0, 0X3180, 0XF141, 0X3300,
    0XF3C1, 0XF281, 0X3240,

    0X3600, 0XF6C1, 0XF781, 0X3740, 0XF501,
    0X35C0, 0X3480, 0XF441,

    0X3C00, 0XFCC1, 0XFD81, 0X3D40, 0XFF01,
    0X3FC0, 0X3E80, 0XFE41,

    0XFA01, 0X3AC0, 0X3B80, 0XFB41, 0X3900,
    0XF9C1, 0XF881, 0X3840,

    0X2800, 0XE8C1, 0XE981, 0X2940, 0XEB01,
    0X2BC0, 0X2A80, 0XEA41,

    0XEE01, 0X2EC0, 0X2F80, 0XEF41, 0X2D00,
    0XEDC1, 0XEC81, 0X2C40,

    0XE401, 0X24C0, 0X2580, 0XE541, 0X2700,
    0XE7C1, 0XE681, 0X2640,

    0X2200, 0XE2C1, 0XE381, 0X2340, 0XE101,
    0X21C0, 0X2080, 0XE041,

    0XA001, 0X60C0, 0X6180, 0XA141, 0X6300,
    0XA3C1, 0XA281, 0X6240,

    0X6600, 0XA6C1, 0XA781, 0X6740, 0XA501,
    0X65C0, 0X6480, 0XA441,

    0X6C00, 0XACC1, 0XAD81, 0X6D40, 0XAF01,
    0X6FC0, 0X6E80, 0XAE41,

    0XAA01, 0X6AC0, 0X6B80, 0XAB41, 0X6900,
    0XA9C1, 0XA881, 0X6840,

    0X7800, 0XB8C1, 0XB981, 0X7940, 0XBB01,
    0X7BC0, 0X7A80, 0XBA41,

    0XBE01, 0X7EC0, 0X7F80, 0XBF41, 0X7D00,
    0XBDC1, 0XBC81, 0X7C40,

    0XB401, 0X74C0, 0X7580, 0XB541, 0X7700,
    0XB7C1, 0XB681, 0X7640,

    0X7200, 0XB2C1, 0XB381, 0X7340, 0XB101,
    0X71C0, 0X7080, 0XB041,

    0X5000, 0X90C1, 0X9181, 0X5140, 0X9301,
    0X53C0, 0X5280, 0X9241,

    0X9601, 0X56C0, 0X5780, 0X9741, 0X5500,
    0X95C1, 0X9481, 0X5440,

    0X9C01, 0X5CC0, 0X5D80, 0X9D41, 0X5F00,
    0X9FC1, 0X9E81, 0X5E40,

    0X5A00, 0X9AC1, 0X9B81, 0X5B40, 0X9901,
    0X59C0, 0X5880, 0X9841,

    0X8801, 0X48C0, 0X4980, 0X8941, 0X4B00,
    0X8BC1, 0X8A81, 0X4A40,

    0X4E00, 0X8EC1, 0X8F81, 0X4F40, 0X8D01,
    0X4DC0, 0X4C80, 0X8C41,

    0X4400, 0X84C1, 0X8581, 0X4540, 0X8701,
    0X47C0, 0X4680, 0X8641,

    0X8201, 0X42C0, 0X4380, 0X8341, 0X4100,
    0X81C1, 0X8081, 0X4040

};
static unsigned char tbcrch[] = {
    0, 193, 129, 64, 1, 192, 128, 65, 1, 192, 128, 65, 0, 193, 129, 64, 1, 192, 128, 65, 0, 193, 129, 64, 0, 193, 129, 64, 1, 192, 128, 65,
    1, 192, 128, 65, 0, 193, 129, 64, 0, 193, 129, 64, 1, 192, 128, 65, 0, 193, 129, 64, 1, 192, 128, 65, 1, 192, 128, 65, 0, 193, 129, 64,
    1, 192, 128, 65, 0, 193, 129, 64, 0, 193, 129, 64, 1, 192, 128, 65, 0, 193, 129, 64, 1, 192, 128, 65, 1, 192, 128, 65, 0, 193, 129, 64,
    0, 193, 129, 64, 1, 192, 128, 65, 1, 192, 128, 65, 0, 193, 129, 64, 1, 192, 128, 65, 0, 193, 129, 64, 0, 193, 129, 64, 1, 192, 128, 65,
    1, 192, 128, 65, 0, 193, 129, 64, 0, 193, 129, 64, 1, 192, 128, 65, 0, 193, 129, 64, 1, 192, 128, 65, 1, 192, 128, 65, 0, 193, 129, 64,
    0, 193, 129, 64, 1, 192, 128, 65, 1, 192, 128, 65, 0, 193, 129, 64, 1, 192, 128, 65, 0, 193, 129, 64, 0, 193, 129, 64, 1, 192, 128, 65,
    0, 193, 129, 64, 1, 192, 128, 65, 1, 192, 128, 65, 0, 193, 129, 64, 1, 192, 128, 65, 0, 193, 129, 64, 0, 193, 129, 64, 1, 192, 128, 65,
    1, 192, 128, 65, 0, 193, 129, 64, 0, 193, 129, 64, 1, 192, 128, 65, 0, 193, 129, 64, 1, 192, 128, 65, 1, 192, 128, 65, 0, 193, 129, 64};

static unsigned char tbcrcl[] = {
    0,   192, 193, 1,   195, 3,   2,   194, 198, 6,   7,   199, 5,   197, 196, 4,   204, 12,  13,  205, 15,  207, 206, 14,  10,  202, 203, 11,  201,
    9,   8,   200, 216, 24,  25,  217, 27,  219, 218, 26,  30,  222, 223, 31,  221, 29,  28,  220, 20,  212, 213, 21,  215, 23,  22,  214, 210, 18,
    19,  211, 17,  209, 208, 16,  240, 48,  49,  241, 51,  243, 242, 50,  54,  246, 247, 55,  245, 53,  52,  244, 60,  252, 253, 61,  255, 63,  62,
    254, 250, 58,  59,  251, 57,  249, 248, 56,  40,  232, 233, 41,  235, 43,  42,  234, 238, 46,  47,  239, 45,  237, 236, 44,  228, 36,  37,  229,
    39,  231, 230, 38,  34,  226, 227, 35,  225, 33,  32,  224, 160, 96,  97,  161, 99,  163, 162, 98,  102, 166, 167, 103, 165, 101, 100, 164, 108,
    172, 173, 109, 175, 111, 110, 174, 170, 106, 107, 171, 105, 169, 168, 104, 120, 184, 185, 121, 187, 123, 122, 186, 190, 126, 127, 191, 125, 189,
    188, 124, 180, 116, 117, 181, 119, 183, 182, 118, 114, 178, 179, 115, 177, 113, 112, 176, 80,  144, 145, 81,  147, 83,  82,  146, 150, 86,  87,
    151, 85,  149, 148, 84,  156, 92,  93,  157, 95,  159, 158, 94,  90,  154, 155, 91,  153, 89,  88,  152, 136, 72,  73,  137, 75,  139, 138, 74,
    78,  142, 143, 79,  141, 77,  76,  140, 68,  132, 133, 69,  135, 71,  70,  134, 130, 66,  67,  131, 65,  129, 128, 64};

static unsigned short ccitt_table[256] = {
    0x0000, 0x1021, 0x2042, 0x3063, 0x4084, 0x50A5, 0x60C6, 0x70E7, 0x8108, 0x9129, 0xA14A, 0xB16B, 0xC18C, 0xD1AD, 0xE1CE, 0xF1EF, 0x1231, 0x0210, 0x3273,
    0x2252, 0x52B5, 0x4294, 0x72F7, 0x62D6, 0x9339, 0x8318, 0xB37B, 0xA35A, 0xD3BD, 0xC39C, 0xF3FF, 0xE3DE, 0x2462, 0x3443, 0x0420, 0x1401, 0x64E6, 0x74C7,
    0x44A4, 0x5485, 0xA56A, 0xB54B, 0x8528, 0x9509, 0xE5EE, 0xF5CF, 0xC5AC, 0xD58D, 0x3653, 0x2672, 0x1611, 0x0630, 0x76D7, 0x66F6, 0x5695, 0x46B4, 0xB75B,
    0xA77A, 0x9719, 0x8738, 0xF7DF, 0xE7FE, 0xD79D, 0xC7BC, 0x48C4, 0x58E5, 0x6886, 0x78A7, 0x0840, 0x1861, 0x2802, 0x3823, 0xC9CC, 0xD9ED, 0xE98E, 0xF9AF,
    0x8948, 0x9969, 0xA90A, 0xB92B, 0x5AF5, 0x4AD4, 0x7AB7, 0x6A96, 0x1A71, 0x0A50, 0x3A33, 0x2A12, 0xDBFD, 0xCBDC, 0xFBBF, 0xEB9E, 0x9B79, 0x8B58, 0xBB3B,
    0xAB1A, 0x6CA6, 0x7C87, 0x4CE4, 0x5CC5, 0x2C22, 0x3C03, 0x0C60, 0x1C41, 0xEDAE, 0xFD8F, 0xCDEC, 0xDDCD, 0xAD2A, 0xBD0B, 0x8D68, 0x9D49, 0x7E97, 0x6EB6,
    0x5ED5, 0x4EF4, 0x3E13, 0x2E32, 0x1E51, 0x0E70, 0xFF9F, 0xEFBE, 0xDFDD, 0xCFFC, 0xBF1B, 0xAF3A, 0x9F59, 0x8F78, 0x9188, 0x81A9, 0xB1CA, 0xA1EB, 0xD10C,
    0xC12D, 0xF14E, 0xE16F, 0x1080, 0x00A1, 0x30C2, 0x20E3, 0x5004, 0x4025, 0x7046, 0x6067, 0x83B9, 0x9398, 0xA3FB, 0xB3DA, 0xC33D, 0xD31C, 0xE37F, 0xF35E,
    0x02B1, 0x1290, 0x22F3, 0x32D2, 0x4235, 0x5214, 0x6277, 0x7256, 0xB5EA, 0xA5CB, 0x95A8, 0x8589, 0xF56E, 0xE54F, 0xD52C, 0xC50D, 0x34E2, 0x24C3, 0x14A0,
    0x0481, 0x7466, 0x6447, 0x5424, 0x4405, 0xA7DB, 0xB7FA, 0x8799, 0x97B8, 0xE75F, 0xF77E, 0xC71D, 0xD73C, 0x26D3, 0x36F2, 0x0691, 0x16B0, 0x6657, 0x7676,
    0x4615, 0x5634, 0xD94C, 0xC96D, 0xF90E, 0xE92F, 0x99C8, 0x89E9, 0xB98A, 0xA9AB, 0x5844, 0x4865, 0x7806, 0x6827, 0x18C0, 0x08E1, 0x3882, 0x28A3, 0xCB7D,
    0xDB5C, 0xEB3F, 0xFB1E, 0x8BF9, 0x9BD8, 0xABBB, 0xBB9A, 0x4A75, 0x5A54, 0x6A37, 0x7A16, 0x0AF1, 0x1AD0, 0x2AB3, 0x3A92, 0xFD2E, 0xED0F, 0xDD6C, 0xCD4D,
    0xBDAA, 0xAD8B, 0x9DE8, 0x8DC9, 0x7C26, 0x6C07, 0x5C64, 0x4C45, 0x3CA2, 0x2C83, 0x1CE0, 0x0CC1, 0xEF1F, 0xFF3E, 0xCF5D, 0xDF7C, 0xAF9B, 0xBFBA, 0x8FD9,
    0x9FF8, 0x6E17, 0x7E36, 0x4E55, 0x5E74, 0x2E93, 0x3EB2, 0x0ED1, 0x1EF0};

static unsigned short fcs_table[256] = {
    0x0000, 0x1189, 0x2312, 0x329b, 0x4624, 0x57ad, 0x6536, 0x74bf, 0x8c48, 0x9dc1,
    0xaf5a, 0xbed3, 0xca6c, 0xdbe5, 0xe97e, 0xf8f7, 0x1081, 0x0108, 0x3393, 0x221a,
    0x56a5, 0x472c, 0x75b7, 0x643e, 0x9cc9, 0x8d40, 0xbfdb, 0xae52, 0xdaed, 0xcb64,
    0xf9ff, 0xe876, 0x2102, 0x308b, 0x0210, 0x1399, 0x6726, 0x76af, 0x4434, 0x55bd,
    0xad4a, 0xbcc3, 0x8e58, 0x9fd1, 0xeb6e, 0xfae7, 0xc87c, 0xd9f5, 0x3183, 0x200a,
    0x1291, 0x0318, 0x77a7, 0x662e, 0x54b5, 0x453c, 0xbdcb, 0xac42, 0x9ed9, 0x8f50,
    0xfbef, 0xea66, 0xd8fd, 0xc974, 0x4204, 0x538d, 0x6116, 0x709f, 0x0420, 0x15a9,
    0x2732, 0x36bb, 0xce4c, 0xdfc5, 0xed5e, 0xfcd7, 0x8868, 0x99e1, 0xab7a, 0xbaf3,
    0x5285, 0x430c, 0x7197, 0x601e, 0x14a1, 0x0528, 0x37b3, 0x263a, 0xdecd, 0xcf44,
    0xfddf, 0xec56, 0x98e9, 0x8960, 0xbbfb, 0xaa72, 0x6306, 0x728f, 0x4014, 0x519d,
    0x2522, 0x34ab, 0x0630, 0x17b9, 0xef4e, 0xfec7, 0xcc5c, 0xddd5, 0xa96a, 0xb8e3,
    0x8a78, 0x9bf1, 0x7387, 0x620e, 0x5095, 0x411c, 0x35a3, 0x242a, 0x16b1, 0x0738,
    0xffcf, 0xee46, 0xdcdd, 0xcd54, 0xb9eb, 0xa862, 0x9af9, 0x8b70, 0x8408, 0x9581,
    0xa71a, 0xb693, 0xc22c, 0xd3a5, 0xe13e, 0xf0b7, 0x0840, 0x19c, 0x2b52, 0x3adb,
    0x4e64, 0x5fed, 0x6d76, 0x7cff, 0x9489, 0x8500, 0xb79b, 0xa612, 0xd2ad, 0xc324,
    0xf1bf, 0xe036, 0x18c1, 0x0948, 0x3bd3, 0x2a5a, 0x5ee5, 0x4f6c, 0x7df7, 0x6c7e,
    0xa50a, 0xb483, 0x8618, 0x9791, 0xe32e, 0xf2a7, 0xc03c, 0xd1b5, 0x2942, 0x38cb,
    0x0a50, 0x1bd9, 0x6f66, 0x7eef, 0x4c74, 0x5dfd, 0xb58b, 0xa402, 0x9699, 0x8710,
    0xf3af, 0xe226, 0xd0bd, 0xc134, 0x39c3, 0x284a, 0x1ad1, 0x0b58, 0x7fe7, 0x6e6e,
    0x5cf5, 0x4d7c, 0xc60c, 0xd785, 0xe51e, 0xf497, 0x8028, 0x91a1, 0xa33a, 0xb2b3,
    0x4a44, 0x5bcd, 0x6956, 0x78df, 0x0c60, 0x1de9, 0x2f72, 0x3efb, 0xd68d, 0xc704,
    0xf59f, 0xe416, 0x90a9, 0x8120, 0xb3bb, 0xa232, 0x5ac5, 0x4b4c, 0x79d7, 0x685e,
    0x1ce1, 0x0d68, 0x3ff3, 0x2e7a, 0xe70e, 0xf687, 0xc41c, 0xd595, 0xa12a, 0xb0a3,
    0x8238, 0x93b1, 0x6b46, 0x7acf, 0x4854, 0x59dd, 0x2d62, 0x3ceb, 0x0e70, 0x1ff9,
    0xf78f, 0xe606, 0xd49d, 0xc514, 0xb1ab, 0xa022, 0x92b9, 0x8330, 0x7bc7, 0x6a4e,
    0x58d5, 0x495c, 0x3de3, 0x2c6a, 0x1ef1, 0x0f78};

CheckManager::CheckManager() { Init(); }
CheckManager::~CheckManager() {}

CheckManager &CheckManager::GetInstance() {
  static CheckManager ckMgr;
  return ckMgr;
}

void CheckManager::Init() {
  checkFuncMap["crc"] = [](const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf) -> int

  {
    if (srclen < 0) {
      return -1;
    }

    int i = 0;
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
    if (srclen <= 0) {
      return -1;
    }
    uint8_t uchSum = 0;
    for (int i = 0; i < srclen; i++) {
      uchSum += src[i];
    }
    uchSum = 256 - uchSum;

    buf.resize(1);
    buf[0] = uchSum;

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

  checkFuncMap["crc16fcs"] = [](const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf) -> int {
    uint16_t fcs = 0xFFFF;

    while(srclen--) {
      fcs = (fcs>>8)^fcs_table[(fcs^*src++)&0xFF];
    }

    buf.resize(2);
    if (!bigendian) {
      buf[0] = fcs & 0xFF;
      buf[1] = (fcs >> 8) & 0xFF;
    } else {
      buf[0] = (fcs >> 8) & 0xFF;
      buf[1] = fcs & 0xFF;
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

  // ibmcrc
  checkFuncMap["crc16ibm"] = [](const uint8_t *src, int srclen, bool bigendian, std::vector<uint8_t> &buf) -> int {
    uint32_t i;

    uint16_t crc = 0;

    for (i = 0; i < srclen; i++) {
      crc = IBMCRC(crc, src[i]);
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
}

CheckFunc CheckManager::GetCheckFunc(const std::string &name) {
  try {
    return checkFuncMap.at(name);
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
  }

  return nullptr;
}
}  // namespace check
}  // namespace drivers
