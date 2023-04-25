#include "assets_packet.h"

uint8_t AssetsRequestPacket::HexMap[] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};
AssetsRequestPacket::AssetsRequestPacket(CommandType mode, const std::string& protocol, int addr, int code, int regBegin, int regNum)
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

int AssetsRequestPacket::pack() {
  int len = 8;
  if (mode_ == CommandType::WriteCommand) {  //写模式

    if ((code_ & 0xff) == 0x43) {
      buf.resize(14);
      buf[0] = addr_;
      buf[1] = code_ & 0xff;
      buf[2] = 0x09;
      buf[3] = 0x03;
      for (int i = 0; i < args.size(); i++) {
        buf[4] = args[0];
      }
      buf[5] = 0x12;
      buf[6] = 0xC0;
      buf[7] = 0x00;
      buf[8] = 0x01;
      buf[9] = 0x00;
      buf[10] = 0x01;
      buf[11] = uLen_;
      std::vector<uint8_t> crc;
      check_(buf.data(), buf.size() - 2, false, crc);
      buf[buf.size() - 2] = crc[0];
      buf[buf.size() - 1] = crc[1];
      len = buf.size();
    } else {
      int argLen = args.size();
      buf.resize(((regNum_ > 1) ? 9 : 6) + argLen);
      buf[0] = addr_;
      buf[1] = code_ & 0xff;
      buf[2] = (regBegin_ >> 8) & 0xff;
      buf[3] = (regBegin_ >> 0) & 0xff;
      if (regNum_ > 1) {
        buf[4] = (regNum_ >> 8) & 0xff;
        buf[5] = (regNum_ >> 0) & 0xff;
        buf[6] = args.size();
      }
      int argsOffset = (regNum_ > 1) ? 7 : 4;
      for (int i = 0; i < args.size(); i++) {
        buf[argsOffset + i] = args[i];
      }
      std::vector<uint8_t> crc;
      check_(buf.data(), buf.size() - 2, false, crc);
      buf[buf.size() - 2] = crc[0];
      buf[buf.size() - 1] = crc[1];
      len = buf.size();
    }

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

  return len;
}
int AssetsRequestPacket::unpack() { return 0; }

bool AssetsRequestPacket::Merge(uint regBegin, uint regEnd) {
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

AssetsResponsePacket::AssetsResponsePacket(const std::string& protocol, int addr, int code, int regBegin, int regNum)
    : addr_(addr), code_(code), regBegin_(regBegin), regNum_(regNum) {
  type_ = ModbusType::kModbusRTU;
  check_ = CheckManager::GetInstance().GetCheckFunc("crc");
  headerSize_ = 3;  //地址位(1)+功能码(1)+长度(1)
}

int AssetsResponsePacket::pack() { return 0; };
int AssetsResponsePacket::unpack() {
  int size = buf.size();
  if (size > headerSize_ + 2) {
    // 0x43
    if ((code_ & 0xff) == 0x43) {
      if (buf[1] == 0x43) {
        return size;
      } else {
        return -1;
      }
    }

    //计算CRC
    // TODO::有的数据包可能尾部多些字节，现在的写法会导致计算CRC失败 ，接收超时
    std::vector<uint8_t> crc;
    check_(buf.data(), size - 2, false, crc);
    if ((crc[0] == buf[size - 2]) && (crc[1] == buf[size - 1])) {
      return size;  // CRC OK,存在一个数据包
    }
  }

  return 0;
};

int AssetsResponsePacket::GetRegisterBitOffset(uint32_t regBegin) { return headerSize_ * 8 + GetRegisterBitNum() * (regBegin - regBegin_); }

int AssetsResponsePacket::GetRegisterBitNum() {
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

bool AssetsResponsePacket::Merge(uint regBegin, uint regEnd) {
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
int AssetsRequestPacket::SetULen(int uLen) {
  uLen_ = uLen;
  return 0;
}