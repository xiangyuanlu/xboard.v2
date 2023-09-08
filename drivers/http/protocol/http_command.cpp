

#include "http_command.h"

#include <absl/strings/numbers.h>
#include <absl/strings/ascii.h>
#include <nlohmann/json.hpp>

#include <memory>

#include "http_packet.h"
#include "log/log.h"

HttpCommand::HttpCommand(CommandType mode, const std::string &reqMethod, const std::string &reqPath, const std::string &ip, const int &port,
                         const std::string &body, const std::string &check) {
  command_type_ = mode;
  request_ = std::make_shared<HttpRequestPacket>(mode, reqMethod, reqPath, ip, port, body, check);
  response_ = std::make_shared<HttpResponsePacket>(mode, reqMethod, reqPath, ip, port, body, check);
}

//动态构建一个写命令
std::shared_ptr<ICommand> HttpCommand::Clone(std::variant<int64_t, double, std::string> &val) {
  // //请求包
  auto req = std::dynamic_pointer_cast<HttpRequestPacket>(request_);

  std::shared_ptr<HttpCommand> cmd =
      std::make_shared<HttpCommand>(CommandType::WriteCommand, req->reqMethod_, req->reqPath_, req->ip_, req->port_, req->body_, req->check_);
  //生成要写入的参数

  cmd->board_ = this->board_;
  cmd->spots_ = spots_;

  std::string args;
  std::string spot_id;
  if (spots_.size() > 0) {
    Spot &spot = *spots_[0];
    spot_id = spot.resource_id;
    if (val.index() == 2) {
      std::string inTxt = std::get<2>(val);
      if (auto kv = spot.stsMapper_.find(inTxt); kv != spot.stsMapper_.end()) {
        val = (int64_t)(kv->second);
      }
    }
    switch (val.index()) {
      case 0:
        args = std::to_string(std::get<0>(val));
        break;
      case 1:
        args = std::to_string(std::get<1>(val));
        break;
      case 2:
        args = std::get<2>(val);
        break;

      default:
        break;
    }
    auto reqNew = std::dynamic_pointer_cast<HttpRequestPacket>(cmd->request_);
    std::lock_guard<std::mutex> lock(reqNew->mtxCmdArgs_);
    reqNew->args = std::move(args);

    return cmd;
  }
  return nullptr;
}

int HttpCommand::GetReqMethod() {
  auto httpReq = std::dynamic_pointer_cast<HttpRequestPacket>(request_);
  std::string reqMethodStr = absl::AsciiStrToUpper(httpReq->reqMethod_);
  if (reqMethodStr == "POST") {
    return HttpType::TPost;
  }
  return HttpType::TGet;
}

std::string HttpCommand::GetReqPath() {
  auto httpReq = std::dynamic_pointer_cast<HttpRequestPacket>(request_);
  return httpReq->reqPath_;
}

void HttpCommand::UpdateReqParams(const std::string& spotId, unsigned char* buffer, int size) {
  std::string spotVal;
  for (int i = 0; i < size; i++) {
    spotVal += buffer[i];
  }
  auto httpReq = std::dynamic_pointer_cast<HttpRequestPacket>(request_);
  // 根据当前门禁事件结果更新下一次请求参数
  if (httpReq->reqPath_.find("/dac?action=get_event") != std::string::npos) {
    nlohmann::json js;
    int record_index = 0;
    int alarm_index = 0;
    try {
      js = nlohmann::json::parse(spotVal);
      if (js.find("data") != js.end()) {
        auto data = js["data"];
        record_index = data["record_last_get"].get<int32_t>();
        alarm_index = data["alarm_last_get"].get<int32_t>();
      }
      // 为了保持与北向传入参数一致，这里手动组一个json字符串
      nlohmann::json argsJs;
      argsJs["record_index"] = record_index;
      argsJs["alarm_index"] = alarm_index;
      std::lock_guard<std::mutex> lock(httpReq->mtxCmdArgs_);
      httpReq->args = argsJs.dump();
    } catch (const std::exception &e) {
      Error("parse json failed, args:{}", spotVal);
      return;
    }
  }
}

void HttpCommand::ResetReqParams(const std::string& args) {
  auto httpReq = std::dynamic_pointer_cast<HttpRequestPacket>(request_);
  std::lock_guard<std::mutex> lock(httpReq->mtxCmdArgs_);
  httpReq->args = args;
}