#include <absl/strings/str_format.h>
#include <absl/time/civil_time.h>
#include <absl/time/clock.h>
#include <absl/time/time.h>
#include <command_log.h>
CommandLog::CommandLog(int id) : id_(id) {}

int CommandLog::LogRequest(const char* buffer, int size) {
  std::string pkgTxt = absl::FormatCivilTime(absl::ToCivilSecond(absl::Now(), absl::LocalTimeZone()));
  pkgTxt += " send: ";
  for (int i = 0; i < size; i++) {
    absl::StrAppendFormat(&pkgTxt, "%x", buffer[i]);
  }
  logPacket_.push_back(std::move(pkgTxt));

  return 0;
}
int CommandLog::LogResponse(const char* buffer, int size) {
  std::string pkgTxt = absl::FormatCivilTime(absl::ToCivilSecond(absl::Now(), absl::LocalTimeZone()));
  pkgTxt += " recv: ";
  for (int i = 0; i < size; i++) {
    absl::StrAppendFormat(&pkgTxt, "%x", buffer[i]);
  }
  logPacket_.push_back(std::move(pkgTxt));

  return 0;
}

int CommandLog::LogSpot(std::vector<std::string>& params) {
  logSpot_.push_back(std::move(params));

  return 0;
}