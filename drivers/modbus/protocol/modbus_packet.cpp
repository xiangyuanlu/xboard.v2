#include "modbus_packet.h"

ModbusRequestPacket::ModbusRequestPacket(const std::string& protocol, uint32_t addr, uint32_t code, uint32_t regBegin, uint32_t regSize) {
  if (protocol == "modbusRTU_PDU") {
    type = ModbusType::kModbusRTU_PDU;
    check_ = CheckManager::GetInstance().GetCheckFunc("crc16modbus");
  } else if (protocol == "modbusTCP") {
    type = ModbusType::kModbusTCP;
  } else if (protocol == "modbusASCII") {
    type = ModbusType::kModbusASCII;
    check_ = CheckManager::GetInstance().GetCheckFunc("lrc");
  } else {
    type = ModbusType::kModbusRTU;
    check_ = CheckManager::GetInstance().GetCheckFunc("crc16modbus");
  }
}

int ModbusRequestPacket::pack() {
  switch (type) {
    case ModbusType::kModbusASCII: {
      buf.resize(1 + 7 * 2 + 2);  //=17 header 0x3A ':'+ data (7*2) +tail (0x0d 0x0a)
      buf[0] = addr_;
      buf[1] = code_;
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
      buf[1] = code_;
      buf[2] = (regBegin_ >> 8) & 0xff;
      buf[3] = (regBegin_ >> 0) & 0xff;
      buf[4] = ((regNum_ > 1) >> 8) & 0xff;
      buf[5] = ((regNum_ > 1) >> 0) & 0xff;

      std::vector<uint8_t> crc;
      check_(buf.data(), 6, true, crc);
      buf[6] = crc[0];
      buf[7] = crc[1];
    } break;
    default: {
      buf.resize(8);
      buf[0] = addr_;
      buf[1] = code_;
      buf[2] = (regBegin_ >> 8) & 0xff;
      buf[3] = (regBegin_ >> 0) & 0xff;
      buf[4] = (regNum_ >> 8) & 0xff;
      buf[5] = (regNum_ >> 0) & 0xff;

      std::vector<uint8_t> crc;
      check_(buf.data(), 6, true, crc);
      buf[6] = crc[0];
      buf[7] = crc[1];
    } break;
  }

  return 0;
}
int ModbusRequestPacket::unpack() { return 0; }