
#include <command.h>
#include <command_log.h>
#include <spdlog/fmt/chrono.h>

CommandLog::CommandLog(Command& cmd) : cmd_(cmd) {
  id_ = cmd.id_;
  errCode_ = cmd.cmdSts_;

  if (CommandSended(errCode_)) {
    LogRequest(cmd.request_->buf.data(), cmd.request_->buf.size());
  }
  if (CommandReceived(errCode_)) {
    LogResponse(cmd.response_->buf.data(), cmd.response_->buf.size());
  }
}
int CommandLog::LogRequest(unsigned char* buffer, int size) {
  auto time = std::chrono::round<std::chrono::milliseconds>(cmd_.request_->timestamp);
  auto milli = (time.time_since_epoch() % std::chrono::seconds(1)).count();
  std::string pkgTxt = fmt::format("{:%H:%M:%S}.{:03}", time, milli);
  pkgTxt += " send: ";

  std::vector<unsigned char> vv;

  for (int i = 0; i < size; i++) {
    vv.push_back(buffer[i]);
  }
  pkgTxt += fmt::format("{:02X}", fmt::join(vv, " "));

  logPacket_.push_back(std::move(pkgTxt));

  return 0;
}
int CommandLog::LogResponse(unsigned char* buffer, int size) {
  auto time = std::chrono::round<std::chrono::milliseconds>(cmd_.response_->timestamp);
  auto milli = (time.time_since_epoch() % std::chrono::seconds(1)).count();
  std::string pkgTxt = fmt::format("{:%H:%M:%S}.{:03}", time, milli);
  std::vector<unsigned char> vv;

  for (int i = 0; i < size; i++) {
    vv.push_back(buffer[i]);
  }
  pkgTxt += fmt::format("{:02X}", fmt::join(vv, " "));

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