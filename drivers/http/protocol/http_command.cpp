

#include "http_command.h"

#include <absl/strings/numbers.h>

#include <memory>

#include "http_packet.h"

HttpCommand::HttpCommand(CommandType mode, const std::string &reqMethod, const std::string &reqPath,
                         const std::string &ip, const int &port, const std::string &body, const std::string &check) {
  command_type_ = mode;
  request_ = std::make_shared<HttpRequestPacket>(mode, reqMethod, reqPath, ip, port, body, check);
  response_ = std::make_shared<HttpResponsePacket>(mode, reqMethod, reqPath, ip, port, body, check);
}

//动态构建一个写命令
std::shared_ptr<ICommand> HttpCommand::Clone(std::variant<int64_t, double, std::string> &val) {
  // //请求包
  // auto req = std::dynamic_pointer_cast<HttpRequestPacket>(request_);
  // auto resp = std::dynamic_pointer_cast<HttpResponsePacket>(response_);
  // std::shared_ptr<HttpCommand> cmd = std::make_shared<HttpCommand>(
  //     CommandType::WriteCommand, req->protocol_, req->addr_, req->code_, req->regBegin_, req->regNum_);
  // //生成要写入的参数

  // cmd->board_ = this->board_;
  // int bitNum = resp->GetRegisterBitNum() * req->regNum_;
  // int byteNum = (bitNum + 7) / 8;

  // if (byteNum < 2) {
  //   byteNum = 2;
  // }
  // std::string args(byteNum, 0);
  // if (spots_.size() > 0) {
  //   Spot &spot = *spots_[0];

  //   if (val.index() == 2) {
  //     std::string inTxt = std::get<2>(val);
  //     if (auto kv = spot.stsMapper_.find(inTxt); kv != spot.stsMapper_.end()) {
  //       val = (int64_t)(kv->second);
  //     } else if (spot.value_type < XbrotherValueType::VString) {
  //       double inVal;
  //       if (absl::SimpleAtod(inTxt, &inVal) == false) {
  //         return nullptr;
  //       }
  //       val = inVal;
  //     }
  //   }

  //   if (spots_[0]->spot_parser_->Parse((uint8_t *)args.data(), byteNum, val)) {
  //     auto reqNew = std::dynamic_pointer_cast<HttpRequestPacket>(cmd->request_);
  //     reqNew->args = std::move(args);
  //     return cmd;
  //   }
  // }
  return nullptr;
}
