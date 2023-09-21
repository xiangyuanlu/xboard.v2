#include "iec104_command_log.h"

#include <spdlog/fmt/chrono.h>

int IEC104CommandLog::count = 0;
IEC104CommandLog::IEC104CommandLog() {
  commandId = count;
  count = (count + 1) % 65535;
}

int IEC104CommandLog::logRequest(uint8_t* buffer, int size) {
  auto time = std::chrono::round<std::chrono::milliseconds>(std::chrono::system_clock::now());
  auto milli = (time.time_since_epoch() % std::chrono::seconds(1)).count();
  std::string pkgTxt = fmt::format("{:%H:%M:%S}.{:03} snd: ", time, milli);

  if (hex_) {
    std::vector<uint8_t> vv;

    for (int i = 0; i < size; i++) {
      vv.push_back(buffer[i]);
    }
    pkgTxt += fmt::format("{:02X}", fmt::join(vv, " "));
  } else {
    pkgTxt += std::string((char*)buffer, size);
  }

  logPacket_.push_back(std::move(pkgTxt));

  return 0;
}

int IEC104CommandLog::logResponse(uint8_t* buffer, int size) {
  auto time = std::chrono::round<std::chrono::milliseconds>(std::chrono::system_clock::now());
  auto milli = (time.time_since_epoch() % std::chrono::seconds(1)).count();
  std::string pkgTxt = fmt::format("{:%H:%M:%S}.{:03} rcv: ", time, milli);

  if (hex_) {
    std::vector<unsigned char> vv;
    for (int i = 0; i < size; i++) {
      vv.push_back(buffer[i]);
    }
    pkgTxt += fmt::format("{:02X}", fmt::join(vv, " "));
  } else {
    pkgTxt += std::string((char*)buffer, size);
  }

  logPacket_.push_back(std::move(pkgTxt));

  return 0;
}

int IEC104CommandLog::logSpot(std::vector<std::string>& params) {
  logSpot_.push_back(params);
  return 0;
}

std::vector<std::string>& IEC104CommandLog::packageList() {
  return logPacket_;
}

std::vector<std::vector<std::string>>& IEC104CommandLog::spotList() {
  return logSpot_;
}

int IEC104CommandLog::CmdId() const {
  return commandId;
}