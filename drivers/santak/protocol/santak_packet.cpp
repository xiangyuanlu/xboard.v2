

#include "santak_packet.h"

SantakRequestPacket::SantakRequestPacket(PacketMode mode) : mode_(mode) {}
int SantakRequestPacket::pack() { return 0; }
int SantakRequestPacket::unpack() { return 0; }

int SantakResponcePacket::pack() { return 0; }
int SantakResponcePacket::unpack() { return 0; }