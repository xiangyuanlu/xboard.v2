#include "lecs_packet.h"

int LecsReadSendPacket::pack() {
  buf[0] = 0x7E;
  buf[1] = asciibuf[ver >> 4];
  buf[2] = asciibuf[ver & 0x0F];
  buf[3] = asciibuf[addr >> 4];
  buf[4] = asciibuf[addr & 0x0F];
  buf[5] = asciibuf[cid1 >> 4];
  buf[6] = asciibuf[cid1 & 0x0F];
  buf[7] = asciibuf[cid2 >> 4];
  buf[8] = asciibuf[cid2 & 0x0F];
  std::variant<int64_t, double, std::string> value = (int64_t)0;
  CodecParam codecparam;
  uint8_t *lencheck;
  encode_func(value, codecparam, lencheck);
  buf[9] = lencheck[0];
  buf[10] = lencheck[1];
  buf[11] = lencheck[2];
  buf[12] = lencheck[3];
  std::vector<uint8_t> checksum;
  check_func(&buf[1], 12, true, checksum);
  buf[13] = checksum[0];
  buf[14] = checksum[1];
  buf[15] = checksum[2];
  buf[16] = checksum[3];
  buf[17] = 0x0D;
  return 18;
}

int LecsReadRecvPacket::unpack() {
  if (buf.front() != 0x7E) return -1;  //包错误
  if (buf.back() != 0x0D) return -2;   //未收完 或者 包错误

  check_func(&buf[1], buf.size() - 6, true, result);
  if (result[0] != buf[buf.size() - 5] && result[1] != buf[buf.size() - 4] && result[2] != buf[buf.size() - 3] && result[3] != buf[buf.size() - 2])
    return -3;  //校验错误

  //解析错误
  if (ver != TwoHexCharToChar(buf[1], buf[2])) {
    SPDLOG_ERROR("lecs recv package version is wrong");
    return -4;
  }

  if (addr != TwoHexCharToChar(buf[3], buf[4])) {
    SPDLOG_ERROR("lecs recv package addr is wrong");
    return -4;
  }
  if (cid1 != TwoHexCharToChar(buf[5], buf[6])) {
    SPDLOG_ERROR("lecs recv package cid1 is wrong");
    return -4;
  }
  if (TwoHexCharToChar(buf[7], buf[8]) != 0) {
    SPDLOG_ERROR("lecs recv package error code is : {0}", TwoHexCharToChar(buf[7], buf[8]));
    return -4;
  }
  len = (TwoHexCharToChar(buf[9], buf[10]) << 8) | (TwoHexCharToChar(buf[11], buf[12]));
  if (!len) {
    SPDLOG_ERROR("lecs recv package date's length is zero");
    return -4;
  }
  std::vector<uint8_t>().swap(result);
  for (int i = 13; i < len + 13; i++) {
    result.push_back(buf[i]);
  }

  return 0;
}

int LecsWriteSendPacket::pack() {
  buf[0] = 0x7E;
  buf[1] = asciibuf[ver >> 4];
  buf[2] = asciibuf[ver & 0x0F];
  buf[3] = asciibuf[addr >> 4];
  buf[4] = asciibuf[addr & 0x0F];
  buf[5] = asciibuf[cid1 >> 4];
  buf[6] = asciibuf[cid1 & 0x0F];
  buf[7] = asciibuf[cid2 >> 4];
  buf[8] = asciibuf[cid2 & 0x0F];
  std::variant<int64_t, double, std::string> value = (int64_t)0;
  CodecParam codecparam;
  uint8_t *lencheck;
  encode_func(value, codecparam, lencheck);
  buf[9] = lencheck[0];
  buf[10] = lencheck[1];
  buf[11] = lencheck[2];
  buf[12] = lencheck[3];
  std::vector<uint8_t> checksum;
  check_func(&buf[1], 12, true, checksum);
  buf[13] = checksum[0];
  buf[14] = checksum[1];
  buf[15] = checksum[2];
  buf[16] = checksum[3];
  buf[17] = 0x0D;
  return 18;
  return 0;
}

int LecsWriteRecvPacket::unpack() { return 0; }