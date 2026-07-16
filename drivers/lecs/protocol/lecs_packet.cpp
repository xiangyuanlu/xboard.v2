

#include "lecs_packet.h"

static const char HexASCII[] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};

LecsRequestPacket::LecsRequestPacket(CommandType mode, int addr, int ver, int cid1, int cid2, int size, std::string cmdInfo)
    : mode_(mode), addr_(addr), ver_(ver), cid1_(cid1), cid2_(cid2), size_(size), cmdInfo_(cmdInfo) {
  check_ = CheckManager::GetInstance().GetCheckFunc("checksum");
}
int LecsRequestPacket::pack() {
  if (mode_ == CommandType::ReadCommand) {
    buf.resize(18 + cmdInfo_.size());
    buf[0] = 0x7E;
    buf[1] = HexASCII[ver_ >> 4];
    buf[2] = HexASCII[ver_ & 0x0F];
    buf[3] = HexASCII[addr_ >> 4];
    buf[4] = HexASCII[addr_ & 0x0F];
    buf[5] = HexASCII[cid1_ >> 4];
    buf[6] = HexASCII[cid1_ & 0x0F];
    buf[7] = HexASCII[cid2_ >> 4];
    buf[8] = HexASCII[cid2_ & 0x0F];

    uint8_t lencheck[4];
    int len = cmdInfo_.size();
    LecsLen(len, lencheck);
    buf[9] = lencheck[0];
    buf[10] = lencheck[1];
    buf[11] = lencheck[2];
    buf[12] = lencheck[3];
    int index = 12;
    for (int i = 0; i < cmdInfo_.size(); i++) {
      buf[++index] = cmdInfo_[i];
    }

    std::vector<uint8_t> checksum;
    check_(&buf[1], index, true, checksum);
    buf[++index] = checksum[0];
    buf[++index] = checksum[1];
    buf[++index] = checksum[2];
    buf[++index] = checksum[3];
    buf[++index] = 0x0D;
    return index + 1;
  } else {
    if (cmdInfo_.size() < 0) {
      buf.resize(18 + size_);
    } else {
      buf.resize(18 + size_ + cmdInfo_.size());
    }

    buf[0] = 0x7E;
    buf[1] = HexASCII[ver_ >> 4];
    buf[2] = HexASCII[ver_ & 0x0F];
    buf[3] = HexASCII[addr_ >> 4];
    buf[4] = HexASCII[addr_ & 0x0F];
    buf[5] = HexASCII[cid1_ >> 4];
    buf[6] = HexASCII[cid1_ & 0x0F];
    buf[7] = HexASCII[cid2_ >> 4];
    buf[8] = HexASCII[cid2_ & 0x0F];

    uint8_t lencheck[4];
    int len = args.size();
    int index = 12;

    LecsLen(len + cmdInfo_.size(), lencheck);
    buf[9] = lencheck[0];
    buf[10] = lencheck[1];
    buf[11] = lencheck[2];
    buf[12] = lencheck[3];
    for (int i = 0; i < cmdInfo_.size(); i++) {
      buf[++index] = cmdInfo_[i];
    }
    for (int i = 0; i < len; i++) {
      buf[++index] = args[i];
    }

    std::vector<uint8_t> checksum;
    check_(&buf[1], index, true, checksum);
    buf[++index] = checksum[0];
    buf[++index] = checksum[1];
    buf[++index] = checksum[2];
    buf[++index] = checksum[3];
    buf[++index] = 0x0D;
    return index + 1;
  }
}
int LecsRequestPacket::unpack() { return 0; }

int LecsResponsePacket::pack() { return 0; }
int LecsResponsePacket::unpack() {
  int size = buf.size();
  if (size < 13) {
    errMsg_ = "DATALEN_ERR";
    return 0;
  }

  int ver = (translate(buf[1]) << 4) | translate(buf[2]);
  int addr = (translate(buf[3]) << 4) | translate(buf[4]);
  int RTN = (translate(buf[7]) << 4) | translate(buf[8]);
  if (buf[0] != 0x7E) {
    errMsg_ = "HEAD_ERR|" + std::to_string(0x7E) + "|" + std::to_string(buf[0]);
    return -1;
  }

  // 从LENID字段解析实际数据长度，更新totalLen_
  if (size >= 13) {
    int n1 = translate(buf[9]);
    int n2 = translate(buf[10]);
    int n3 = translate(buf[11]);
    int n4 = translate(buf[12]);
    int dataLen = (n2 << 8) | (n3 << 4) | n4;
    if (dataLen > 0) {
      totalLen_ = 18 + dataLen;  // 固定头(13) + 数据(dataLen) + 校验(4) + 结尾(1)
    }
  }

  if (buf[size - 1] != 0x0D) {
    //可能还没有收包完全
    errMsg_ = "TAIL_ERR|" + std::to_string(0x0D) + "|" + std::to_string(buf[size - 1]);
    return 0;
  }
  if (ver != ver_) {
    errMsg_ = "VER_ERR|" + std::to_string(ver_) + "|" + std::to_string(ver);
    return -1;
  }
  if (addr != addr_) {
    errMsg_ = "ADDR_ERR|" + std::to_string(addr_) + "|" + std::to_string(addr);
    return -1;
  }
  if (RTN != 0) {
    errMsg_ = "RTN_RETURN_ERR|" + std::to_string(RTN);
    return -1;
  }
  if (size < totalLen_) {
    errMsg_ =
        "LENGTH_ERR|" + std::to_string(totalLen_) + "|" + std::to_string(size);
    return 0;
  }
  return totalLen_;
}

LecsResponsePacket::LecsResponsePacket(int addr, int ver) {
  addr_ = addr;
  ver_ = ver;
  totalLen_ = 18;
}

inline static void LecsLen(const int& length, uint8_t* buf) {
  int sum = 0;
  sum = ((length >> 8) & 0xF) + ((length >> 4) & 0xF) + (length & 0xF);
  sum = (~sum + 1) & 0x000F;
  sum = (sum << 12) + length;

  buf[0] = ((sum >> 12) & 0xF) > 9 ? ((sum >> 12) & 0xF) + 0x37 : ((sum >> 12) & 0xF) + 0x30;
  buf[1] = ((sum >> 8) & 0xF) > 9 ? ((sum >> 8) & 0xF) + 0x37 : ((sum >> 8) & 0xF) + 0x30;
  buf[2] = ((sum >> 4) & 0xF) > 9 ? ((sum >> 4) & 0xF) + 0x37 : ((sum >> 4) & 0xF) + 0x30;
  buf[3] = (sum & 0xF) > 9 ? (sum & 0xF) + 0x37 : (sum & 0xF) + 0x30;
  return;
}

static int translate(uint8_t num) {
  int res = 0;
  if (num >= 0x30 && num <= 0x39) {
    res = num - 0x30;
  } else if (num >= 0x41 && num <= 0x46) {
    res = num - 0x37;
  }
  return res;
}