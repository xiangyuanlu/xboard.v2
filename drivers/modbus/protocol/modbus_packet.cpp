#include "modbus_packet.h"

namespace {
constexpr std::size_t kMaxModbusFrameSize = 65535;
constexpr int kFrameLengthError = -4;
constexpr int kCrcError = -5;
}  // namespace

uint8_t ModbusRequestPacket::HexMap[] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};
ModbusRequestPacket::ModbusRequestPacket(CommandType mode, const std::string& protocol, int addr, int code, int regBegin, int regNum)
    : mode_(mode), addr_(addr), code_(code), regBegin_(regBegin), regNum_(regNum), protocol_(protocol) {
  if (protocol == "modbusRTU_PDU") {
    type_ = ModbusType::kModbusRTU_PDU;
    check_ = CheckManager::GetInstance().GetCheckFunc("crc");
  } else if (protocol == "modbusTCP") {
    type_ = ModbusType::kModbusTCP;
  } else if (protocol == "modbusASCII") {
    type_ = ModbusType::kModbusASCII;
    check_ = CheckManager::GetInstance().GetCheckFunc("lrc");

  } else {
    type_ = ModbusType::kModbusRTU;
    check_ = CheckManager::GetInstance().GetCheckFunc("crc");
  }
}

int ModbusRequestPacket::pack() {
  switch (type_) {
    case ModbusType::kModbusASCII: {
      if (mode_ == CommandType::WriteCommand) {
        int argLen = args.size();
        int payloadLen = argLen + 4;
        if (regNum_ > 1) {
          payloadLen += 3;
        }
        buf.resize(1 + payloadLen * 2 + 2 + 2);

        buf[1] = addr_;
        buf[2] = code_ & 0xff;
        buf[3] = (regBegin_ >> 8) & 0xff;
        buf[4] = (regBegin_ >> 0) & 0xff;
        if (regNum_ > 1 || buf[2] == 0x10) {
          buf[5] = (regNum_ >> 8) & 0xff;
          buf[6] = (regNum_ >> 0) & 0xff;
          buf[7] = args.size();
          for (int i = 0; i < args.size(); i++) {
            buf[8 + i] = args[i];
          }
        } else {
          for (int i = 0; i < args.size(); i++) {
            buf[5 + i] = args[i];
          }
        }

        std::vector<uint8_t> crc;
        check_(buf.data(), payloadLen, false, crc);
        buf[payloadLen + 1] = crc[0];

        buf[buf.size() - 1] = 0x0a;
        buf[buf.size() - 2] = 0x0d;

        for (int i = payloadLen + 1; i >= 0; i--) {
          buf[payloadLen * 2 + 2] = HexMap[buf[i] & 0x0f];
          buf[payloadLen * 2 + 1] = HexMap[(buf[i] >> 4) & 0x0f];
        }
        buf[0] = ':';
      } else {
        buf.resize(1 + 7 * 2 + 2);  //=17 header 0x3A ':'+ data (7*2) +tail (0x0d 0x0a)
        buf[0] = addr_;
        buf[1] = code_ & 0xff;
        buf[2] = (regBegin_ >> 8) & 0xff;
        buf[3] = (regBegin_ >> 0) & 0xff;
        buf[4] = (regNum_ >> 8) & 0xff;
        buf[5] = (regNum_ >> 0) & 0xff;

        std::vector<uint8_t> crc;
        check_(buf.data(), 6, false, crc);
        buf[6] = crc[0];

        buf[16] = 0x0a;
        buf[15] = 0x0d;
        for (int i = 6; i >= 0; i--) {
          buf[14 - (6 - i) * 2] = HexMap[buf[i] & 0x0f];
          buf[13 - (6 - i) * 2] = HexMap[(buf[i] >> 4) & 0x0f];
        }
        buf[0] = ':';
      }

    } break;
    case ModbusType::kModbusTCP: {
      if (mode_ == CommandType::WriteCommand) {
        int argLen = args.size();
        buf.resize(((regNum_ > 1) ? 9 : 6) + argLen + 6 - 2);
        buf[0] = 0;  //可以任意
        buf[1] = 0;
        buf[2] = 0;  //必须为 0000,代表 Modbus协议
        buf[3] = 0;

        buf[4] = 0;
        buf[5] = 4 + (regNum_ > 1 ? (3 + args.size()) : args.size());  //固定是6
        buf[6] = addr_;
        buf[7] = code_ & 0xff;
        buf[8] = (regBegin_ >> 8) & 0xff;
        buf[9] = (regBegin_ >> 0) & 0xff;
        if (regNum_ > 1 || buf[7] == 0x10) {
          buf[10] = (regNum_ >> 8) & 0xff;
          buf[11] = (regNum_ >> 0) & 0xff;
          buf[12] = args.size();
        }
        int argsOffset = (regNum_ > 1 || buf[7] == 0x10) ? 13 : 10;
        for (int i = 0; i < args.size(); i++) {
          buf[argsOffset + i] = args[i];
        }
      } else {
        buf.resize(12);
        buf[0] = 0;  //可以任意
        buf[1] = 0;
        buf[2] = 0;  //必须为 0000,代表 Modbus协议
        buf[3] = 0;

        buf[4] = 0;
        buf[5] = 6;  //固定是6

        buf[6] = addr_;
        buf[7] = code_ & 0xff;
        buf[8] = (regBegin_ >> 8) & 0xff;
        buf[9] = (regBegin_ >> 0) & 0xff;
        buf[10] = (regNum_ >> 8) & 0xff;
        buf[11] = (regNum_ >> 0) & 0xff;
      }
    } break;
    case ModbusType::kModbusRTU_PDU: {
      if (mode_ == CommandType::WriteCommand) {
      } else {
        buf.resize(8);
        buf[0] = addr_;
        buf[1] = code_ & 0xff;
        buf[2] = (regBegin_ >> 8) & 0xff;
        buf[3] = (regBegin_ >> 0) & 0xff;
        buf[4] = ((regNum_ > 1) >> 8) & 0xff;
        buf[5] = ((regNum_ > 1) >> 0) & 0xff;

        std::vector<uint8_t> crc;
        check_(buf.data(), 6, false, crc);
        buf[6] = crc[0];
        buf[7] = crc[1];
      }

    } break;
    default: {
      if (mode_ == CommandType::WriteCommand) {  //写模式
        int argLen = args.size();
        buf.resize(((regNum_ > 1) ? 9 : 6) + argLen);
        buf[0] = addr_;
        buf[1] = code_ & 0xff;
        buf[2] = (regBegin_ >> 8) & 0xff;
        buf[3] = (regBegin_ >> 0) & 0xff;
        if (regNum_ > 1 || buf[1] == 0x10) {
          buf[4] = (regNum_ >> 8) & 0xff;
          buf[5] = (regNum_ >> 0) & 0xff;
          buf[6] = args.size();
        }
        int argsOffset = (regNum_ > 1 || buf[1] == 0x10) ? 7 : 4;
        for (int i = 0; i < args.size(); i++) {
          buf[argsOffset + i] = args[i];
        }
        std::vector<uint8_t> crc;
        check_(buf.data(), buf.size() - 2, false, crc);
        buf[buf.size() - 2] = crc[0];
        buf[buf.size() - 1] = crc[1];
      } else {  //读模式
        buf.resize(8);
        buf[0] = addr_;
        buf[1] = code_ & 0xff;
        buf[2] = (regBegin_ >> 8) & 0xff;
        buf[3] = (regBegin_ >> 0) & 0xff;
        buf[4] = (regNum_ >> 8) & 0xff;
        buf[5] = (regNum_ >> 0) & 0xff;

        std::vector<uint8_t> crc;
        check_(buf.data(), 6, false, crc);
        buf[6] = crc[0];
        buf[7] = crc[1];
      }

    } break;
  }

  return 0;
}
int ModbusRequestPacket::unpack() { return 0; }

bool ModbusRequestPacket::Merge(uint regBegin, uint regEnd) {
  if (regNum_ <= 0) {
    regBegin_ = regBegin;
    regNum_ = regEnd - regBegin + 1;
    return true;
  }

  //寄存器不连续 返回false
  if (regEnd < regBegin_ || regBegin > (regBegin_ + regNum_)) return false;

  int tRegBegin = std::min(regBegin, regBegin_);
  int tRegEnd = std::max(regBegin_ + regNum_ - 1, regEnd);

  regBegin_ = tRegBegin;
  regNum_ = tRegEnd - tRegBegin + 1;

  return true;
}

ModbusResponsePacket::ModbusResponsePacket(CommandType mode, const std::string& protocol, int addr, int code, int regBegin, int regNum)
    : mode_(mode), addr_(addr), code_(code), regBegin_(regBegin), regNum_(regNum) {
  if (protocol == "modbusRTU_PDU") {
    type_ = ModbusType::kModbusRTU_PDU;
    check_ = CheckManager::GetInstance().GetCheckFunc("crc");
    headerSize_ = 4;  //地址位(1)+功能码(1)+长度(2)
  } else if (protocol == "modbusTCP") {
    type_ = ModbusType::kModbusTCP;
    headerSize_ = 2 + 2 + 2 + 1 + 1 + 1;
  } else if (protocol == "modbusASCII") {
    type_ = ModbusType::kModbusASCII;
    check_ = CheckManager::GetInstance().GetCheckFunc("lrc");
    headerSize_ = 3;  //按转码以后的buff算
  } else {
    type_ = ModbusType::kModbusRTU;
    check_ = CheckManager::GetInstance().GetCheckFunc("crc");
    headerSize_ = 3;  //地址位(1)+功能码(1)+长度(1)
  }
  errMsg_ = "";
}

int ModbusResponsePacket::pack() { return 0; };
int ModbusResponsePacket::unpack() {
  const std::size_t size = buf.size();
  if ((type_ == ModbusType::kModbusRTU || type_ == ModbusType::kModbusRTU_PDU ||
       type_ == ModbusType::kModbusTCP) &&
      size > kMaxModbusFrameSize) {
    errMsg_ = "FRAME_TOO_LONG|" + std::to_string(kMaxModbusFrameSize) + "|" + std::to_string(size);
    return kFrameLengthError;
  }

  auto checkFrameSize = [this, size](std::size_t expectedSize) {
    if (expectedSize > kMaxModbusFrameSize) {
      errMsg_ = "FRAME_TOO_LONG|" + std::to_string(kMaxModbusFrameSize) + "|" + std::to_string(expectedSize);
      return kFrameLengthError;
    }
    if (size < expectedSize) {
      return 0;
    }
    if (size > expectedSize) {
      errMsg_ = "FRAME_LEN_ERR|" + std::to_string(expectedSize) + "|" + std::to_string(size);
      return kFrameLengthError;
    }
    return 1;
  };

  switch (type_) {
    case ModbusType::kModbusRTU: {
      if (size < 2) {
        return 0;
      }
      if (buf[0] != (addr_ & 0xff)) {
        errMsg_ = "ADDR_ERR|" + std::to_string(addr_) + "|" + std::to_string(buf[0]);
        return -1;
      }
      if (buf[1] != (code_ & 0xff)) {
        errMsg_ = "FUNCCODE_ERR|" + std::to_string(code_) + "|" + std::to_string(buf[1]);
        return -2;
      }

      std::size_t expectedSize = 8;
      if (mode_ == CommandType::ReadCommand) {
        if (size < headerSize_) {
          return 0;
        }
        std::size_t expectByteNums =
            (static_cast<std::size_t>(regNum_) * GetRegisterBitNum() + 7) / 8;
        if (buf[2] != expectByteNums) {
          errMsg_ = "BYTELEN_ERR|" + std::to_string(expectByteNums) + "|" + std::to_string(buf[2]);
          return -3;
        }
        expectedSize = headerSize_ + static_cast<std::size_t>(buf[2]) + 2;
      }

      int frameSizeStatus = checkFrameSize(expectedSize);
      if (frameSizeStatus <= 0) {
        return frameSizeStatus;
      }

      std::vector<uint8_t> crc;
      check_(buf.data(), static_cast<int>(expectedSize - 2), false, crc);
      if ((crc[0] == buf[expectedSize - 2]) && (crc[1] == buf[expectedSize - 1])) {
        return static_cast<int>(expectedSize);
      }

      errMsg_ = "CRC_ERR|" + std::to_string(crc[0] << 8 | crc[1]) + "|" +
                std::to_string(buf[expectedSize - 2] << 8 | buf[expectedSize - 1]);
      return kCrcError;
    } break;
    case ModbusType::kModbusRTU_PDU: {
      if (size < 2) {
        return 0;
      }
      if (buf[0] != (addr_ & 0xff)) {
        errMsg_ = "ADDR_ERR|" + std::to_string(addr_) + "|" + std::to_string(buf[0]);
        return -1;
      }
      if (buf[1] != (code_ & 0xff)) {
        errMsg_ = "FUNCCODE_ERR|" + std::to_string(code_) + "|" + std::to_string(buf[1]);
        return -2;
      }

      std::size_t expectedSize = 8;
      if (mode_ == CommandType::ReadCommand) {
        if (size < headerSize_) {
          return 0;
        }
        uint16_t payloadLen = (static_cast<uint16_t>(buf[2]) << 8) | buf[3];
        std::size_t expectByteNums =
            (static_cast<std::size_t>(regNum_) * GetRegisterBitNum() + 7) / 8;
        if (payloadLen != expectByteNums) {
          errMsg_ = "BYTELEN_ERR|" + std::to_string(expectByteNums) + "|" + std::to_string(payloadLen);
          return -3;
        }
        expectedSize = headerSize_ + static_cast<std::size_t>(payloadLen) + 2;
      }

      int frameSizeStatus = checkFrameSize(expectedSize);
      if (frameSizeStatus <= 0) {
        return frameSizeStatus;
      }

      std::vector<uint8_t> crc;
      check_(buf.data(), static_cast<int>(expectedSize - 2), false, crc);
      if ((crc[0] == buf[expectedSize - 2]) && (crc[1] == buf[expectedSize - 1])) {
        return static_cast<int>(expectedSize);
      }

      errMsg_ = "CRC_ERR|" + std::to_string(crc[0] << 8 | crc[1]) + "|" +
                std::to_string(buf[expectedSize - 2] << 8 | buf[expectedSize - 1]);
      return kCrcError;
    } break;
    case ModbusType::kModbusTCP: {
      if (size < mdbsHeaderSize_) {
        return 0;
      }

      uint16_t payloadLen = (static_cast<uint16_t>(buf[4]) << 8) | buf[5];
      std::size_t expectedSize = mdbsHeaderSize_ + static_cast<std::size_t>(payloadLen);
      if (payloadLen < 2) {
        errMsg_ = "FRAME_LEN_ERR|2|" + std::to_string(payloadLen);
        return kFrameLengthError;
      }

      if (size >= 8) {
        if (buf[6] != addr_) {
          errMsg_ = "ADDR_ERR|" + std::to_string(addr_) + "|" + std::to_string(buf[6]);
          return -1;
        }
        if (buf[7] != (code_ & 0xff)) {
          errMsg_ = "FUNCCODE_ERR|" + std::to_string(code_) + "|" + std::to_string(buf[7]);
          return -2;
        }
      }
      if (mode_ == CommandType::ReadCommand) {
        if (payloadLen < 3) {
          errMsg_ = "FRAME_LEN_ERR|3|" + std::to_string(payloadLen);
          return kFrameLengthError;
        }
        if (size >= headerSize_) {
          std::size_t expectByteNums =
              (static_cast<std::size_t>(regNum_) * GetRegisterBitNum() + 7) / 8;
          if (buf[8] != expectByteNums) {
            errMsg_ = "BYTELEN_ERR|" + std::to_string(expectByteNums) + "|" + std::to_string(buf[8]);
            return -3;
          }
        }
      }

      int frameSizeStatus = checkFrameSize(expectedSize);
      if (frameSizeStatus <= 0) {
        return frameSizeStatus;
      }
      return static_cast<int>(expectedSize);
    } break;
    case ModbusType::kModbusASCII: {
      if (size > 2) {
        //校验起始符
        if (buf[0] != 0x3A) {
          errMsg_ = "HEAD_ERR|" + std::to_string(0x3A) + "|" + std::to_string(buf[0]);
          return -1;
        }

        if ((buf[size - 1] == 0x0a) && (buf[size - 2] == 0x0d)) {
          //重新解析成16进制格式

          int len = (size - 3) / 2;
          for (int i = 0; i < len; i++) {
            uint8_t hi = buf[1 + i * 2];
            if (hi >= '0' && hi <= '9') {
              hi = hi - '0';
            } else if (hi >= 'A' && hi <= 'F') {
              hi = hi - 'A' + 10;
            } else if (hi >= 'a' && hi <= 'f') {
              hi = hi - 'a' + 10;
            }
            uint8_t lo = buf[2 + i * 2];
            if (lo >= '0' && lo <= '9') {
              lo = lo - '0';
            } else if (lo >= 'A' && lo <= 'F') {
              lo = lo - 'A' + 10;
            } else if (lo >= 'a' && lo <= 'f') {
              lo = lo - 'a' + 10;
            }

            buf[i] = (hi << 4) | lo;
          }
          //校验功能码
          if (buf[0] != addr_) {
            errMsg_ = "ADDR_ERR|" + std::to_string(addr_) + "|" + std::to_string(buf[0]);
            return -1;
          } else if (buf[1] != (code_ & 0xff)) {
            errMsg_ = "FUNCCODE_ERR|" + std::to_string(code_) + "|" + std::to_string(buf[1]);
            return -1;
          }

          if (mode_ == CommandType::ReadCommand) {
            //读指令校验len
            int expectByteNums = (regNum_ * GetRegisterBitNum()) % 8 == 0 ? regNum_ * GetRegisterBitNum() / 8 : ((regNum_ * GetRegisterBitNum()) / 8) + 1;
            if (buf[2] != expectByteNums) {
              //字节数量校验
              errMsg_ = "BYTELEN_ERR|" + std::to_string(expectByteNums) + "|" + std::to_string(buf[2]);
              return -1;
            }
          }
          // lrc
          std::vector<uint8_t> lrcVec;
          check_(buf.data(), len - 1, false, lrcVec);

          if (lrcVec[0] == buf[len - 1]) {
            return len;
          }
          errMsg_ = "LRC_ERR|" + std::to_string(lrcVec[0]) + "|" +
                    std::to_string(buf[len - 1]);
        }
      }
    } break;
  }
  return 0;
};

int ModbusResponsePacket::GetRegisterBitOffset(uint32_t regBegin) { return headerSize_ * 8 + GetRegisterBitNum() * (regBegin - regBegin_); }

int ModbusResponsePacket::GetRegisterBitNum() {
  int regBits = (code_ >> 8) & 0xff;

  if (regBits == 0) {
    switch (code_ & 0xff) {
      case 0x01:
      case 0x02:
      case 0x05:
      case 0x0f:
        regBits = 1;
        break;
      default:
        regBits = 16;
    }
  }
  return regBits;
}

bool ModbusResponsePacket::Merge(uint regBegin, uint regEnd) {
  if (regNum_ <= 0) {
    regBegin_ = regBegin;
    regNum_ = regEnd - regBegin + 1;
    return true;
  }

  //寄存器不连续 返回false
  if (regEnd < regBegin_ || regBegin > (regBegin_ + regNum_)) return false;
  //返回的数据长度过长 返回false

  int maxSize = 252;                      // MOdbus RTU 数据包的总长度为256 (-addr:1 -crc:2-code:1)=252
  if (type_ == ModbusType::kModbusTCP) {  // MOdbus TCP 数据包的总长度为65535
    maxSize = 65000;
  }

  int tRegBegin = std::min(regBegin, regBegin_);
  int tRegEnd = std::max(regBegin_ + regNum_ - 1, regEnd);

  int regSize = ((tRegEnd - tRegBegin + 1) * GetRegisterBitNum() + 7) / 8;

  if (regSize > maxSize) return false;

  regBegin_ = tRegBegin;
  regNum_ = tRegEnd - tRegBegin + 1;

  return true;
}
