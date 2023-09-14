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
}