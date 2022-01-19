#include <spdlog/spdlog.h>

#include "../../pkg/check/check.h"
#include "../../pkg/codec/codec.h"
#include "../../pkg/packet.h"
static char asciibuf[16] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};
static uint16_t TwoHexCharToChar(char ch1, char ch2) {
  uint16_t Numb1;
  uint16_t Numb2;

  if (ch1 >= 'A') {
    Numb1 = (toupper(ch1) - '0' - 7) * 16;
  } else {
    Numb1 = (ch1 - '0') * 16;
  }

  if (ch2 >= 'A') {
    Numb2 = (toupper(ch2) - '0' - 7);
  } else {
    Numb2 = (ch2 - '0');
  }

  return (Numb1 + Numb2);
}
class LecsReadSendPacket : public PacketBase {
  public:
  int pack() override;
  int unpack() override;

  public:
  int ver;
  int addr;
  int cid1;
  int cid2;
  EncodeFunc encode_func;
  CheckFunc check_func;
};

class LecsReadRecvPacket : public PacketBase {
  public:
  int pack() override;
  int unpack() override;

  public:
  int ver;
  int addr;
  int cid1;
  CheckFunc check_func;
  DecodeFunc decode_func;

  private:
  int len;
  std::vector<uint8_t> result;
};

class LecsWriteSendPacket : public PacketBase {
  public:
  int pack() override;
  int unpack() override;

  public:
  int ver;
  int addr;
  int cid1;
  int cid2;
  int cmdinfo;
  CheckFunc check_func;
};

class LecsWriteRecvPacket : public PacketBase {
  public:
  int pack() override;
  int unpack() override;
};
