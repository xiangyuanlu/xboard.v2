#include "soe_app.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>
#include <sys/stat.h>
#include <sys/types.h>

#include <chrono>
#include <fstream>

#include "internal/pkg/env/env.h"

#include "board.h"
#include "log/log.h"
#include "soe_command.h"
#include "spot_value_manager.h"

bool SoeAppImpl::SetLuaFile(const std::string& file) {
  if (file.empty()) {
    Error("luaFile is empty");
    return false;
  }

  struct stat info;
  if (0 != stat(file.c_str(), &info)) {
    Error("luaFile:{} does not exist", file);
    return false;
  }

  luaFile = file;

  if (-1 == runtime.LoadFile(luaFile)) {
    Error("lua runtime load luaFile:{} failed", file);
    return false;
  }
  Info("soe_app use lua:{}", luaFile);
  isInited = true;
  return true;
}

bool SoeAppImpl::SetTransfer(ITransfer& transfer) {
  runtime.SetTransfer(&transfer);

  return true;
}

bool SoeAppImpl::IsInited() { return isInited; }

uint64_t SoeAppImpl::GetLastSoeTime(std::string board_id) {
  std::lock_guard<std::mutex> lock(soe_t_mutex);
  std::string  rootfsPath = xbrother::EnvVar::GetInstance()->GetEnvString("RT_ROOT_PATH");
  std::string soe_board_timefile = rootfsPath+".soe_time_" + board_id + ".txt";
  std::ifstream fin(soe_board_timefile);
  int64_t t_soe_last = 0;
  if (!fin) {
    auto tn = std::chrono::time_point_cast<std::chrono::milliseconds>(std::chrono::system_clock::now());
    auto tm = std::chrono::duration_cast<std::chrono::milliseconds>(tn.time_since_epoch());
    t_soe_last = tm.count();
    std::ofstream fout(soe_board_timefile);
    if (fout) {
      fout << t_soe_last;
      fout.close();
    }
  } else {
    fin >> t_soe_last;
    fin.close();
  }
  return t_soe_last;
}

void SoeAppImpl::SetLastSoeTime(std::string board_id, uint64_t t) {
  std::lock_guard<std::mutex> lock(soe_t_mutex);
  std::string  rootfsPath = xbrother::EnvVar::GetInstance()->GetEnvString("RT_ROOT_PATH");
  std::string soe_board_timefile = rootfsPath+".soe_time_" + board_id + ".txt";
  std::ofstream fout(soe_board_timefile);
  if (fout) {
    fout.clear();
    fout << t;
    fout.close();
  }
}

void SoeAppImpl::ProcessSoe(std::shared_ptr<ICommand> pcmd) {
  std::string board_id = "";
  {
    std::shared_ptr<Board> board = pcmd->board_.lock();
    if (nullptr == board) {
      return;
    }
    if (XbrotherStatus::Normal != board->status_.Value()) {
      return;
    }
    board_id = board->board_info_->resource_id;
  }

  auto command = std::dynamic_pointer_cast<SoeCommand>(pcmd);
  std::vector<SpotValue> valList;
  auto& spotList = command->spots_;
  if (spotList.size() < 1) return;

  uint64_t t_soe_next, t_soe_last;
  t_soe_next = t_soe_last = GetLastSoeTime(board_id);

  XbrotherStatus br_sts = XbrotherStatus::Normal;
  auto& flows = command->Flows();
  for (auto& flow : flows) {
    command->retArgs = flow->DO(runtime);

    if (command->retArgs.has_value()) {
      int sts = command->retArgs->get_or("sts", -1);
      if (sts == 0 || -1 == sts) continue;  //没有收到数据

      for (auto& spot : spotList) {
        auto spotMapID = command->spotCmdMap_[spot->resource_id];
        if (spotMapID.empty()) continue;

        auto TableluaVal = command->retArgs->get<sol::optional<sol::table>>(spotMapID);
        if (TableluaVal.has_value()) {
          int tb_size = TableluaVal->size();
          for (int i = 1; i <= tb_size; i++) {
            auto valGet = TableluaVal->get<sol::optional<std::string>>(i);
            std::string valTxt = valGet.value();
            std::map<std::string_view, std::string_view> params = absl::StrSplit(valTxt, absl::ByAnyChar(";="));
            std::string quality_str = std::string(params["quality"]);
            std::string time_str = std::string(params["timestamp"]);
            std::string time_ms_str = std::string(params["time_ms"]);
            std::string val_str = std::string(params["value"]);

            char* pEnd;
            uint64_t timestamp = strtoul(time_str.c_str(), &pEnd, 10);
            uint64_t time_ms = strtoul(time_ms_str.c_str(), &pEnd, 10);
            time_ms += timestamp * 1000;
            uint16_t quality = atoi(quality_str.c_str());
            Debug("soe_app pushValue spot_info id:{}  value:{}  timestamp:{}  time_ms:{}  quality:{} t_soe_last:{}", spot->resource_id.c_str(), val_str.c_str(),
                  timestamp, time_ms, quality, t_soe_last);
            if (time_ms > t_soe_last) {
              valList.emplace_back(
                  spot->standard_id, spot->id, spot->resource_id, val_str,
                  br_sts, timestamp, quality, time_ms, command->reason_);
              if (time_ms > t_soe_next) {
                t_soe_next = time_ms;
              }
            }
            // SOE数据已组装完毕，不再进行测点结果组装
          }
        }
      }
      if (t_soe_next > t_soe_last) {
        t_soe_last = t_soe_next;
        SetLastSoeTime(board_id, t_soe_last);
      }
      if (valList.size() > 0) {
        auto brd = command->board_.lock();
        if (brd != nullptr) {
          SpotValue brdVal;
          brdVal.resource_id = brd->board_info_->resource_id;
          brdVal.status = brd->status_.Value();
          brdVal.value = std::to_string((int)brdVal.status);
          brdVal.timestamp = std::time(nullptr);
          brdVal.time_ms = brdVal.timestamp * 1000;
          brdVal.reserve1 = command->reason_;
          SpotValueManager::Instance().AddValue(
              brdVal, valList, !brd->status_.IsEnableValueRule());
        }
      }
    }
  }
}
