#include <absl/strings/str_format.h>
#include <absl/time/civil_time.h>
#include <absl/time/clock.h>
#include <absl/time/time.h>
#include <command.h>
#include <command_log.h>
CommandLog::CommandLog(int id) : id_(id) {}

int CommandLog::LogRequest(const char* buffer, int size) {
  std::string pkgTxt = absl::FormatCivilTime(absl::ToCivilSecond(absl::Now(), absl::LocalTimeZone()));
  pkgTxt += " send: ";
  for (int i = 0; i < size; i++) {
    int hi = (uint32_t(buffer[i]) >> 4) & 0xf;
    if (hi < 10) {
      pkgTxt += (char)('0' + hi);
    } else {
      pkgTxt += (char)('A' + (hi - 10));
    }

    int lo = uint32_t(buffer[i]) & 0x0f;
    if (lo < 10) {
      pkgTxt += (char)('0' + lo);
    } else {
      pkgTxt += (char)('A' + (lo - 10));
    }
    pkgTxt += ' ';
  }
  logPacket_.push_back(std::move(pkgTxt));

  return 0;
}
int CommandLog::LogResponse(const char* buffer, int size) {
  std::string pkgTxt = absl::FormatCivilTime(absl::ToCivilSecond(absl::Now(), absl::LocalTimeZone()));
  pkgTxt += " recv: ";
  for (int i = 0; i < size; i++) {
    int hi = (uint32_t(buffer[i]) >> 4) & 0x0f;
    if (hi < 10) {
      pkgTxt += (char)('0' + hi);
    } else {
      pkgTxt += (char)('A' + (hi - 10));
    }

    int lo = uint32_t(buffer[i]) & 0x0f;
    if (lo < 10) {
      pkgTxt += (char)('0' + lo);
    } else {
      pkgTxt += (char)('A' + (lo - 10));
    }
    pkgTxt += ' ';
  }
  logPacket_.push_back(std::move(pkgTxt));

  return 0;
}

int CommandLog::LogSpot(std::vector<std::string>& params) {
  logSpot_.push_back(std::move(params));

  return 0;
}

int CommandLog::CmdId() const { return id_; }
int CommandLog::ErrCode() const { return errCode_; }

std::string CommandLog::ErrMsg() {
  int cmdSts = errCode_ & 0xff;

  switch (cmdSts) {
    case CommandStatus::kStatusSendFail:
      return "send request fail";
    case CommandStatus::kStatusNoResponse:
      return "no response";
    case CommandStatus::kStatusResponseErr:
      return "response format error";
    default:
      break;
  }

  return "success";
}

std::vector<std::string>& CommandLog::PackageList() { return logPacket_; }

std::vector<std::vector<std::string>>& CommandLog::SpotList() { return logSpot_; }