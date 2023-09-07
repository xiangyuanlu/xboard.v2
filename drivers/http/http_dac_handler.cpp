#include "http_dac_handler.h"
#include "board_manager.h"
#include <nlohmann/json.hpp>
#include "log/log.h"
#include "protocol/http_command.h"
#include <absl/strings/str_split.h>
#include "error_code.h"
#include <cinatra.hpp>

#include <chrono>

static std::string GetSpotId(std::shared_ptr<Board> board, const std::string& action) {
  std::string spot_id;
  for (const auto& c : board->cmdById_) {
    std::shared_ptr<HttpCommand> httpCmd = std::dynamic_pointer_cast<HttpCommand>(c.second);
    auto reqPath = httpCmd->GetReqPath();
    if (!httpCmd->spots_.empty() && reqPath.find(action) != std::string::npos) {
      spot_id = httpCmd->spots_[0]->resource_id;
      break;
    }
  }
  return spot_id;
}

static void ResetCmd(std::shared_ptr<Board> board) {
  // 重置读测点（门禁事件）状态量
  for (const auto& cmd : board->read_commands_) {
    std::shared_ptr<HttpCommand> httpCmd = std::dynamic_pointer_cast<HttpCommand>(cmd);
    auto reqPath = httpCmd->GetReqPath();
    if (reqPath.find("get_event") != std::string::npos) {
      nlohmann::json argsJs;
      argsJs["record_index"] = 0;
      argsJs["alarm_index"] = 0;
      httpCmd->ResetReqParams(argsJs.dump());
      break;
    }
  }
}

int HttpDacHandler::Exec(const std::string& board_id, const std::string& url, const std::string& params, std::string& result) {
  auto board = BoardManager::Instance().GetBoard(board_id);
  if (board == nullptr) {
    return AGENT_BOARD_ERROR;
  }
  std::vector<std::string_view> actions = absl::StrSplit(url, absl::ByAnyChar("/"));
  if (actions.size() != 2) {
    return PARAMS_ERROR;
  }

  if (actions[1].find("clean_device") != std::string::npos) {
    ResetCmd(board);
  }

  auto spot_id = GetSpotId(board, std::string(actions[1]));
  if (spot_id.empty()) {
    return NOT_EXIST_ERROR;
  }

  std::shared_ptr<ICommand> cmd = nullptr;
  if (auto kv = board->cmdById_.find(spot_id); kv != board->cmdById_.end()) {
    std::variant<int64_t, double, std::string> valNew = params;
    cmd = kv->second->Clone(valNew);
  }
  if (cmd == nullptr) {
    return NOT_EXIST_ERROR;
  }

  auto httpCmd = std::dynamic_pointer_cast<HttpCommand>(cmd);
  httpCmd->request_->pack();
  auto cli = cinatra::client_factory::instance().new_client();
  std::string req;
  req.assign(httpCmd->request_->buf.begin(), httpCmd->request_->buf.end());

  cinatra::response_data resp;
  if (httpCmd->command_type_ == ReadCommand) {
    resp = cli->get(req, 30);
  } else {
    if (httpCmd->GetReqMethod() == HttpType::TGet) {
      resp = cli->get(req, 30);
    } else {
      auto requst = std::dynamic_pointer_cast<HttpRequestPacket>(httpCmd->request_);
      resp = cli->post(req, requst->body_, 30);
    }
  }

  if (resp.status != 200) {
    Debug("Http request: %s\nresp.status: %d", req, resp.status);
    cli->close();
    return TRANSFER_RECV_ERROR;
  } else if (resp.resp_body.size() == 0) {
    Debug("Http request(no resp): %s", req);
    cli->close();
    return TRANSFER_RECV_ERROR;
  }
  result = resp.resp_body;

  return SUCCESS_X;

  // 暂时先保留，确定后再删掉
  // auto board = BoardManager::Instance().GetBoard(board_id);
  // if (board == nullptr) {
  //   return AGENT_BOARD_ERROR;
  // }
  // std::vector<std::string_view> actions = absl::StrSplit(url, absl::ByAnyChar("/"));
  // if (actions.size() != 2) {
  //   return PARAMS_ERROR;
  // }

  // auto spot_id = GetSpotId(board, url);
  // if (spot_id.empty()) {
  //   return PARAMS_ERROR;
  // }

  // auto cmd_time = std::chrono::system_clock::now();
  // auto cmd_start = std::chrono::time_point_cast<std::chrono::milliseconds>(cmd_time).time_since_epoch().count();
  // std::variant<int64_t, double, std::string> value = params;
  // board->Control(spot_id, value);

  // uint64_t cur_time = cmd_start;
  // std::shared_ptr<Spot> spot = nullptr;
  // for (const auto& c : board->cmdById_) {
  //   std::shared_ptr<HttpCommand> httpCmd = std::dynamic_pointer_cast<HttpCommand>(c.second);
  //   if (!httpCmd->spots_.empty() && httpCmd->spots_[0]->resource_id == spot_id) {
  //     spot = httpCmd->spots_[0];
  //     break;
  //   }
  // }
  // if (spot == nullptr) {
  //   Error("spot not found,spot id:{}", spot_id);
  //   return PARAMS_ERROR;
  // }

  // // 超过3秒请求超时
  // while (cur_time - cmd_start <= 3000)
  // {
  //   // 取最新的测点值返回
  //   if (spot->data_ms >= cmd_start) {
  //     std::lock_guard<std::mutex> lock(spot->mtxVal_);
  //     int valIdx = spot->lastValue_.index();
  //     if (valIdx == 0) {
  //       result = std::to_string(std::get<0>(spot->lastValue_));
  //     } else if (valIdx == 1) {
  //       result = std::to_string(std::get<1>(spot->lastValue_));
  //     } else if (valIdx == 2) {
  //       result = std::get<2>(spot->lastValue_);
  //     }
  //     break;
  //   }
  //   std::this_thread::sleep_for(std::chrono::milliseconds(30));
  //   cur_time = std::chrono::time_point_cast<std::chrono::milliseconds>(std::chrono::system_clock::now()).time_since_epoch().count();
  // }
  // if (result.empty()) {
  //   Error("Dac request timeout, spot id:{}, time elapsed:{}", spot_id, cur_time - cmd_start);
  //   return TRANSFER_RECV_TIMEOUT;
  // }
  // return SUCCESS_X;
}