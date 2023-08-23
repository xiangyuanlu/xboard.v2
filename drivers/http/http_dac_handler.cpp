#include "http_dac_handler.h"
#include "board_manager.h"
#include <nlohmann/json.hpp>
#include "log/log.h"
#include "protocol/http_command.h"
// #include <cinatra.hpp>

#include <chrono>

int HttpDacHandler::Exec(const std::string& board_id, const std::string& params, std::string& result) {
  auto board = BoardManager::Instance().GetBoard(board_id);
  if (board == nullptr) {
    return -1;
  }

  nlohmann::json js;
  try {
    js = nlohmann::json::parse(params);
  } catch (const std::exception& e) {
    Error("json parse failed! {}", params);
    return -1;
  }

  auto spot_id = js.find("resource_id") == js.end() ? "" : js["resource_id"];
  auto reqParams = js.find("data") == js.end() ? "" : js["data"].dump();
  Info("Http AdvancedRPC spot id:{}, params:{}", spot_id, reqParams);
  if (spot_id.empty()) {
    Error("Spot id not exist, params:{}", params);
    return -1;
  }

  auto cmd_time = std::chrono::system_clock::now();
  auto cmd_start = std::chrono::time_point_cast<std::chrono::milliseconds>(cmd_time).time_since_epoch().count();
  std::variant<int64_t, double, std::string> value = reqParams;
  board->Control(spot_id, value);

  uint64_t cur_time = cmd_start;
  std::shared_ptr<Spot> spot = nullptr;
  for (const auto& c : board->cmdById_) {
    std::shared_ptr<Command> cmd = std::dynamic_pointer_cast<Command>(c.second);
    if (!cmd->spots_.empty() && cmd->spots_[0]->resource_id == spot_id) {
      spot = cmd->spots_[0];
      break;
    }
  }
  if (spot == nullptr) {
    Error("spot not found,spot id:{}", spot_id);
    return -1;
  }

  // 超过3秒请求超时
  while (cur_time - cmd_start <= 3000)
  {
    // 取最新的测点值返回
    if (spot->data_ms >= cmd_start) {
      std::lock_guard<std::mutex> lock(spot->mtxVal_);
      int valIdx = spot->lastValue_.index();
      if (valIdx == 0) {
        result = std::to_string(std::get<0>(spot->lastValue_));
      } else if (valIdx == 1) {
        result = std::to_string(std::get<1>(spot->lastValue_));
      } else if (valIdx == 2) {
        result = std::get<2>(spot->lastValue_);
      }
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    cur_time = std::chrono::time_point_cast<std::chrono::milliseconds>(std::chrono::system_clock::now()).time_since_epoch().count();
  }
  if (result.empty()) {
    Error("Dac request timeout, spot id:{}, time elapsed:{}", spot_id, cur_time - cmd_start);
    return -1;
  }
  Info("Dac request result:{}, time elapsed:{}", result, cur_time - cmd_start);
  return 0;
}