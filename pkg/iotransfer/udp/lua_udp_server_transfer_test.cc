#include "udp/lua_udp_server_transfer.h"
#include "udp/udp_server_transfer.h"

#include <arpa/inet.h>
#include <dirent.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstdint>
#include <cstring>
#include <iostream>
#include <map>
#include <string>
#include <vector>

namespace {

using xbrother::transfer::LuaUdpServerTransfer;
using xbrother::transfer::UdpServerTransfer;

bool Check(bool condition, const std::string &message) {
  if (!condition) {
    std::cerr << "FAILED: " << message << std::endl;
  }
  return condition;
}

int CountOpenFds() {
  DIR *directory = opendir("/proc/self/fd");
  if (directory == nullptr) {
    return -1;
  }

  int count = 0;
  while (readdir(directory) != nullptr) {
    ++count;
  }
  closedir(directory);
  return count;
}

uint16_t FindFreePort() {
  int fd = socket(AF_INET, SOCK_DGRAM, 0);
  if (fd == -1) {
    return 0;
  }

  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  address.sin_port = 0;
  if (bind(fd, reinterpret_cast<sockaddr *>(&address), sizeof(address)) != 0) {
    close(fd);
    return 0;
  }

  socklen_t address_length = sizeof(address);
  if (getsockname(fd, reinterpret_cast<sockaddr *>(&address),
                  &address_length) != 0) {
    close(fd);
    return 0;
  }

  const uint16_t port = ntohs(address.sin_port);
  close(fd);
  return port;
}

int CreateSender(const char *source_ip, uint16_t *source_port) {
  int fd = socket(AF_INET, SOCK_DGRAM, 0);
  if (fd == -1) {
    return -1;
  }

  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_port = 0;
  if (inet_pton(AF_INET, source_ip, &address.sin_addr) != 1 ||
      bind(fd, reinterpret_cast<sockaddr *>(&address), sizeof(address)) != 0) {
    close(fd);
    return -1;
  }

  socklen_t address_length = sizeof(address);
  if (getsockname(fd, reinterpret_cast<sockaddr *>(&address),
                  &address_length) != 0) {
    close(fd);
    return -1;
  }
  *source_port = ntohs(address.sin_port);
  return fd;
}

bool SendPayload(int fd, uint16_t destination_port,
                 const std::string &payload) {
  sockaddr_in destination{};
  destination.sin_family = AF_INET;
  destination.sin_port = htons(destination_port);
  destination.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  const ssize_t sent =
      sendto(fd, payload.data(), payload.size(), 0,
             reinterpret_cast<sockaddr *>(&destination), sizeof(destination));
  return sent == static_cast<ssize_t>(payload.size());
}

bool ExpectSocketPayload(int fd, const std::string &expected) {
  pollfd descriptor{};
  descriptor.fd = fd;
  descriptor.events = POLLIN;
  if (!Check(poll(&descriptor, 1, 1000) == 1,
             "timed out waiting for downlink datagram")) {
    return false;
  }

  char buffer[128] = {0};
  const int received = recv(fd, buffer, sizeof(buffer), 0);
  return Check(received == static_cast<int>(expected.size()),
               "unexpected downlink payload length") &&
         Check(std::string(buffer, received) == expected,
               "unexpected downlink payload");
}

bool ExpectPayload(LuaUdpServerTransfer *transfer,
                   const std::string &expected) {
  char buffer[128] = {0};
  const int received = transfer->Recv(buffer, sizeof(buffer), 1000);
  return Check(received == static_cast<int>(expected.size()),
               "unexpected payload length") &&
         Check(std::string(buffer, received) == expected,
               "payload routed to the wrong device queue");
}

bool ExpectPayloadWithSource(LuaUdpServerTransfer *transfer,
                             const std::string &expected,
                             const std::string &source_ip,
                             uint16_t source_port) {
  std::vector<uint8_t> buffer;
  std::map<std::string, std::string> params{{"with_source", "true"}};
  const int received = transfer->RecvWithParam(buffer, params, 1000);
  if (!Check(received == static_cast<int>(expected.size() + 6),
             "unexpected source-prefixed payload length")) {
    return false;
  }

  in_addr address{};
  inet_pton(AF_INET, source_ip.c_str(), &address);
  const uint32_t host_ip = ntohl(address.s_addr);
  const bool source_matches =
      buffer[0] == ((host_ip >> 24) & 0xff) &&
      buffer[1] == ((host_ip >> 16) & 0xff) &&
      buffer[2] == ((host_ip >> 8) & 0xff) &&
      buffer[3] == (host_ip & 0xff) &&
      buffer[4] == ((source_port >> 8) & 0xff) &&
      buffer[5] == (source_port & 0xff);
  return Check(source_matches, "source address metadata is incorrect") &&
         Check(std::string(buffer.begin() + 6, buffer.end()) == expected,
               "source-prefixed payload is incorrect");
}

}  // namespace

int main() {
  const int initial_fd_count = CountOpenFds();
  const uint16_t listen_port = FindFreePort();
  if (!Check(initial_fd_count >= 0 && listen_port != 0,
             "failed to prepare UDP test")) {
    return 1;
  }

  bool ok = true;
  {
    UdpServerTransfer public_transfer(listen_port, 500);
    ok = Check(CountOpenFds() == initial_fd_count + 1,
               "public UDP constructor no longer owns its eventfd") &&
         Check(public_transfer.Connect() == 0,
               "public UDP transfer failed to bind independently") &&
         Check(CountOpenFds() == initial_fd_count + 2,
               "public UDP transfer no longer owns one socket and eventfd") &&
         ok;

    LuaUdpServerTransfer conflicting_lua_transfer(
        listen_port, 500, "127.0.0.2");
    ok = Check(conflicting_lua_transfer.Connect() != 0,
               "Lua UDP listener shared a port with the public UDP mode") &&
         Check(CountOpenFds() == initial_fd_count + 2,
               "failed Lua UDP bind leaked descriptors") &&
         ok;
    public_transfer.Close();
  }
  ok = Check(CountOpenFds() == initial_fd_count,
             "public UDP compatibility check leaked descriptors") &&
       ok;

  uint16_t sender_a_port = 0;
  uint16_t sender_b_port = 0;
  uint16_t sender_c1_port = 0;
  uint16_t sender_c2_port = 0;
  uint16_t sender_unknown_port = 0;
  const int sender_a = CreateSender("127.0.0.2", &sender_a_port);
  const int sender_b = CreateSender("127.0.0.3", &sender_b_port);
  const int sender_c1 = CreateSender("127.0.0.4", &sender_c1_port);
  const int sender_c2 = CreateSender("127.0.0.4", &sender_c2_port);
  const int sender_unknown =
      CreateSender("127.0.0.5", &sender_unknown_port);
  if (!Check(sender_a >= 0 && sender_b >= 0 && sender_c1 >= 0 &&
                 sender_c2 >= 0 && sender_unknown >= 0,
             "failed to create source-address UDP senders")) {
    return 1;
  }

  const int sender_fd_count = CountOpenFds();
  LuaUdpServerTransfer device_a(listen_port, 500, "127.0.0.2");
  LuaUdpServerTransfer device_b(listen_port, 500, "127.0.0.3");
  LuaUdpServerTransfer device_c1(listen_port, 500, "127.0.0.4",
                                 sender_c1_port);
  LuaUdpServerTransfer device_c2(listen_port, 500, "127.0.0.4",
                                 sender_c2_port);
  LuaUdpServerTransfer fallback(listen_port, 500);

  ok = Check(CountOpenFds() == sender_fd_count,
             "constructing routes opened a listener too early") &&
       ok;
  ok = Check(device_a.Connect() == 0 && device_b.Connect() == 0 &&
                 device_c1.Connect() == 0 && device_c2.Connect() == 0 &&
                 fallback.Connect() == 0,
             "failed to start shared UDP listener") &&
       ok;
  ok = Check(CountOpenFds() == sender_fd_count + 2,
             "same-port routes did not share one socket and one eventfd") &&
       ok;

  ok = SendPayload(sender_a, listen_port, "device-a") &&
       SendPayload(sender_b, listen_port, "device-b") &&
       SendPayload(sender_c1, listen_port, "device-c1") &&
       SendPayload(sender_c2, listen_port, "device-c2") && ok;

  char fallback_buffer[32] = {0};
  ok = Check(fallback.Recv(fallback_buffer, sizeof(fallback_buffer), 50) == 0,
             "fallback route received a packet claimed by an exact route") &&
       ok;
  ok = ExpectPayloadWithSource(&device_a, "device-a", "127.0.0.2",
                               sender_a_port) &&
       ExpectPayload(&device_b, "device-b") &&
       ExpectPayload(&device_c1, "device-c1") &&
       ExpectPayload(&device_c2, "device-c2") && ok;

  const std::string implicit_control = "control-a";
  ok = Check(device_a.Send(implicit_control.data(), implicit_control.size()) ==
                 static_cast<int>(implicit_control.size()),
             "failed to send control to the last reported endpoint") &&
       ExpectSocketPayload(sender_a, implicit_control) && ok;
  ok = SendPayload(sender_a, listen_port, "control-ack") &&
       ExpectPayload(&device_a, "control-ack") && ok;

  const std::string prefixed_control = "control-b";
  std::vector<uint8_t> legacy_packet{
      127,
      0,
      0,
      3,
      static_cast<uint8_t>((sender_b_port >> 8) & 0xff),
      static_cast<uint8_t>(sender_b_port & 0xff)};
  legacy_packet.insert(legacy_packet.end(), prefixed_control.begin(),
                       prefixed_control.end());
  ok = Check(device_b.Send(
                 reinterpret_cast<const char *>(legacy_packet.data()),
                 legacy_packet.size()) ==
                 static_cast<int>(prefixed_control.size()),
             "legacy destination prefix is no longer supported") &&
       ExpectSocketPayload(sender_b, prefixed_control) && ok;

  ok = SendPayload(sender_unknown, listen_port, "fallback") && ok;
  ok = ExpectPayload(&fallback, "fallback") && ok;

  device_a.Close();
  device_b.Close();
  device_c1.Close();
  device_c2.Close();
  fallback.Close();
  ok = Check(CountOpenFds() == sender_fd_count,
             "listener socket or eventfd leaked after all routes closed") &&
       ok;

  ok = Check(device_a.Connect() == 0,
             "listener did not reopen after a standby-style close") &&
       ok;
  ok = Check(CountOpenFds() == sender_fd_count + 2,
             "reopened listener has an unexpected FD count") &&
       ok;
  device_a.Close();
  ok = Check(CountOpenFds() == sender_fd_count,
             "reopened listener leaked descriptors after close") &&
       ok;

  close(sender_a);
  close(sender_b);
  close(sender_c1);
  close(sender_c2);
  close(sender_unknown);
  ok = Check(CountOpenFds() == initial_fd_count,
             "test sender descriptors were not released") &&
       ok;

  if (!ok) {
    return 1;
  }
  std::cout << "UDP shared listener routing and FD release verified"
            << std::endl;
  return 0;
}
