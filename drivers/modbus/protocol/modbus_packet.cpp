#include "modbus_packet.h"

ModbusRequestPacket::ModbusRequestPacket(ModbusMode mode, const std::string& protocol, int addr, int code, int regBegin,
                                         int regNum)
    : mode_(mode), addr_(addr), code_(code), regBegin_(regBegin), regNum_(regNum), protocol_(protocol) {
  if (protocol == "modbusRTU_PDU") {
    type_ = ModbusType::kModbusRTU_PDU;
    check_ = CheckManager::GetInstance().GetCheckFunc("crc16modbus");
  } else if (protocol == "modbusTCP") {
    type_ = ModbusType::kModbusTCP;
  } else if (protocol == "modbusASCII") {
    type_ = ModbusType::kModbusASCII;
    check_ = CheckManager::GetInstance().GetCheckFunc("lrc");

  } else {
    type_ = ModbusType::kModbusRTU;
    check_ = CheckManager::GetInstance().GetCheckFunc("crc16modbus");
  }
}

int ModbusRequestPacket::pack() {
  switch (type_) {
    case ModbusType::kModbusASCII: {
      buf.resize(1 + 7 * 2 + 2);  //=17 header 0x3A ':'+ data (7*2) +tail (0x0d 0x0a)
      buf[0] = addr_;
      buf[1] = code_ & 0xff;
      buf[2] = (regBegin_ >> 8) & 0xff;
      buf[3] = (regBegin_ >> 0) & 0xff;
      buf[4] = ((regNum_ > 1) >> 8) & 0xff;
      buf[5] = ((regNum_ > 1) >> 0) & 0xff;

      std::vector<uint8_t> crc;
      check_(buf.data(), 6, true, crc);
      buf[6] = crc[0];

      buf[16] = 0x0a;
      buf[15] = 0x0d;
      for (int i = 6; i >= 0; i--) {
        buf[14 - (6 - i) * 2] = '0' + (buf[i] & 0x0f);
        buf[13 - (6 - i) * 2] = '0' + ((buf[i] >> 8) & 0x0f);
      }
      buf[0] = ':';
    } break;
    case ModbusType::kModbusTCP: {
    } break;
    case ModbusType::kModbusRTU_PDU: {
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
    } break;
    default: {
      if (mode_ == ModbusMode::kModbusWrite) {  //写模式
        int argLen = args.size();
        buf.resize(6 + argLen);
        buf[0] = addr_;
        buf[1] = code_ & 0xff;
        buf[2] = (regBegin_ >> 8) & 0xff;
        buf[3] = (regBegin_ >> 0) & 0xff;

        for (auto c : args) {
          buf[4] = c;  //-1?
        }

        std::vector<uint8_t> crc;
        check_(buf.data(), 4 + argLen, false, crc);
        buf[5 + argLen] = crc[0];
        buf[6 + argLen] = crc[1];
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

ModbusResponsePacket::ModbusResponsePacket(const std::string& protocol, int addr, int code, int regBegin, int regNum)
    : addr_(addr), code_(code), regBegin_(regBegin), regNum_(regNum) {
  if (protocol == "modbusRTU_PDU") {
    type_ = ModbusType::kModbusRTU_PDU;
    check_ = CheckManager::GetInstance().GetCheckFunc("crc16modbus");
    headerSize_ = 4;  //地址位(1)+功能码(1)+长度(2)
  } else if (protocol == "modbusTCP") {
    type_ = ModbusType::kModbusTCP;
    headerSize_ = 2 + 2 + 2 + 1 + 1;
  } else if (protocol == "modbusASCII") {
    type_ = ModbusType::kModbusASCII;
    check_ = CheckManager::GetInstance().GetCheckFunc("lrc");
    headerSize_ = 1 + 2 + 2 + 2;  //':'(1)+地址位(2)+功能码(2)+长度(2)
  } else {
    type_ = ModbusType::kModbusRTU;
    check_ = CheckManager::GetInstance().GetCheckFunc("crc16modbus");
    headerSize_ = 3;  //地址位(1)+功能码(1)+长度(1)
  }
}

int ModbusResponsePacket::pack() { return 0; };
int ModbusResponsePacket::unpack() {
  switch (type_) {
    case ModbusType::kModbusRTU: {
      int size = buf.size();
      if (size > headerSize_ + 2) {
        //计算CRC
        std::vector<uint8_t> crc;
        check_(buf.data(), size - 2, false, crc);
        if ((crc[0] == buf[size - 2]) && (crc[1] == buf[size - 1])) {
          return size;  // CRC OK,存在一个数据包
        }
      }

    } break;
    case ModbusType::kModbusTCP: {
      int size = buf.size();
      if (size > headerSize_) {
      }
    } break;
    case ModbusType::kModbusASCII: {
    } break;
  }

  return 0;
};

int ModbusResponsePacket::GetRegisterBitOffset(uint32_t regBegin) {
  return headerSize_ * 8 + GetRegisterBitNum() * (regBegin - regBegin_);
}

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
