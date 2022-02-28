

#include "lecs_packet.h"

static const char HexASCII[] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};

LecsRequestPacket::LecsRequestPacket(CommandType mode, int addr, int ver, int cid1, int cid2, int size, int cmdInfo)
    : mode_(mode), addr_(addr), ver_(ver), cid1_(cid1), cid2_(cid2), size_(size), cmdInfo_(cmdInfo) {
  check_ = CheckManager::GetInstance().GetCheckFunc("checksum");
}
int LecsRequestPacket::pack() {
  if (mode_ == CommandType::ReadCommand) {
    buf.resize(18);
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
    int len = 0;
    LecsLen(len, lencheck);
    buf[9] = lencheck[0];
    buf[10] = lencheck[1];
    buf[11] = lencheck[2];
    buf[12] = lencheck[3];
    std::vector<uint8_t> checksum;
    check_(&buf[1], 12, true, checksum);
    buf[13] = checksum[0];
    buf[14] = checksum[1];
    buf[15] = checksum[2];
    buf[16] = checksum[3];
    buf[17] = 0x0D;
    return 18;
  } else {
    if (cmdInfo_ < 0) {
      buf.resize(18 + size_);
    } else {
      buf.resize(20 + size_);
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
    if (cmdInfo_ < 0) {
      LecsLen(len, lencheck);
      buf[9] = lencheck[0];
      buf[10] = lencheck[1];
      buf[11] = lencheck[2];
      buf[12] = lencheck[3];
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
    } else {
      len += 2;
      LecsLen(len, lencheck);
      buf[9] = lencheck[0];
      buf[10] = lencheck[1];
      buf[11] = lencheck[2];
      buf[12] = lencheck[3];
      buf[++index] = HexASCII[cmdInfo_ >> 4];
      buf[++index] = HexASCII[cmdInfo_ & 0x0F];

      for (int i = 0; i < args.size(); i++) {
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
}
int LecsRequestPacket::unpack() { return 0; }

int LecsResponsePacket::pack() { return 0; }
int LecsResponsePacket::unpack() {
  int size = buf.size();
  if (size > 2 && (buf[size - 1] == 0x0D)) {
    return size;
  }
  return 0;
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