

#include "lecs_packet.h"

static const char HexASCII[] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};

LecsRequestPacket::LecsRequestPacket(CommandType mode, int addr, int ver, int cid1, int cid2, int size,
                                     std::string cmdInfo)
    : mode_(mode), addr_(addr), ver_(ver), cid1_(cid1), cid2_(cid2), size_(size) {
  check_ = CheckManager::GetInstance().GetCheckFunc("checksum");
  encode_ = codecmanager::GetInstance().GetEncode("LecsLen");
}
int LecsRequestPacket::pack() {
  if (mode_ = CommandType::ReadCommand) {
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

    std::variant<int64_t, double, std::string> value = (int64_t)0;
    CodecParam codecparam;
    uint8_t lencheck[4];
    encode_(value, codecparam, lencheck);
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

    std::variant<int64_t, double, std::string> value = (int64_t)0;
    CodecParam codecparam;
    uint8_t *lencheck;
    encode_(value, codecparam, lencheck);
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
  }
}
int LecsRequestPacket::unpack() { return 0; }

int LecsResponcePacket::pack() { return 0; }
int LecsResponcePacket::unpack() {
  int size = buf.size();
  if (size > 2 && (buf[size - 1] == 0x0d)) {
    return size;
  }
  return 0;
}