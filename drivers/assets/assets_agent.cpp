#include "assets_agent.h"

#include <absl/strings/str_split.h>

#include <nlohmann/json.hpp>

#include "log/log.h"
#include "protocol/assets_command.h"
AssetsAgent::AssetsAgent(const BoardInfo& info) : AbstractAgent(info) {}
AssetsAgent::~AssetsAgent() {}
int AssetsAgent::Control(const std::string& spot_id, const std::variant<int64_t, double, std::string>& value, std::shared_ptr<Board>& brd) {
  do {
    //兼容标准化ID构成的测点ID
    std::vector<std::string> vec = absl::StrSplit(spot_id, "_");
    std::shared_ptr<Command> cmd;
    if (vec.size() >= 5) {
      std::string standID = vec[2] + "_" + vec[3] + "_" + vec[4];
      for (auto& c : brd->cmdById_) {
        cmd = std::dynamic_pointer_cast<Command>(c.second);
        if (!cmd->spots_.empty() && cmd->spots_[0]->standard_id == standID) break;
        cmd = nullptr;
      }
    } else {
      auto kv = brd->cmdById_.find(spot_id);
      if (kv == brd->cmdById_.end()) {
        Error("Can't find write command by spot_id:{}", spot_id);
        return -1;
      }
      cmd = std::dynamic_pointer_cast<Command>(kv->second);
      if (cmd->spots_.size() < 1) {
      }

      Error("Control command has no spot!");
      return -1;
    }
    if (cmd->spots_[0]->name.find("机柜信息") == std::string::npos) break;
    if (value.index() != 2) {
      std::string valTxt;
      switch (value.index()) {
        case 0:
          valTxt = std::to_string(std::get<0>(value));
          break;
        case 1:
          valTxt = std::to_string(std::get<1>(value));
          break;
      }
      Error("Control value format is wrong!  val: {}", valTxt);
      return -1;
    }
    Info("spot:{} , assets control info :{}", spot_id, std::get<2>(value));
    //写机柜信息
    auto uint8ToHexString = [](uint8_t s) {
      char o[3];
      snprintf(o, sizeof(o), "%02X", s);
      std::string o_str(o);
      return o_str;
    };

    std::vector<std::string> ids = absl::StrSplit(cmd->spots_[0]->standard_id, "_");

    nlohmann::json valueJs;
    try {
      valueJs = nlohmann::json::parse(std::get<2>(value));
    } catch (const std::exception& e) {
      Error("asset control json format is wrong: {}", std::get<2>(value));
      return -1;
    }

    std::string new_id = valueJs.at("id");
    uint8_t u_index = (uint8_t)stoi((std::string)valueJs.at("u_index"));  // U位号
    uint8_t new_u_len = (uint8_t)stoi((std::string)valueJs.at("u_len"));  //新的U高
    uint8_t new_u_status = (uint8_t)stoi((std::string)valueJs.at("status"));
    uint8_t old_u_len = 0;
    if (valueJs.at("old_u_len") != "") {
      old_u_len = (uint8_t)stoi((std::string)valueJs.at("old_u_len"));
    }
    int max_count = (new_u_len > old_u_len) ? new_u_len : old_u_len;

    std::string Cabinet_info = "";
    if (new_u_status == 1) {  //灭灯组包，id：全FF，U高：1，状态：新状态
      uint8_t count = new_u_len;
      while (count-- > 0) {
        Cabinet_info += "FFFFFFFFFFFFFFFF01" + uint8ToHexString(new_u_status);  //设置主U和从U的信息
      }
    } else if (new_u_status == 4) {  //定位 组包
      uint8_t count = new_u_len;
      while (count-- > 0) {
        Cabinet_info += "FFFFFFFFFFFFFFFF01" + uint8ToHexString(new_u_status);  //设置主U和从U的信息
      }
      if (old_u_len > new_u_len) {  //旧U高大于新U高，需清掉多的U位信息
        count = old_u_len - new_u_len;
        while (count-- > 0) {
          Cabinet_info += "FFFFFFFFFFFFFFFF0101";  //清空对应的机柜信息, id: FFFFFFFFFFFFFFFF,
                                                   // u_len: 1, u_status: 1-空闲
        }
      }
    } else if (new_u_status == 2) {  //占位 组包
      /* 组包规则：
          1、旧U高 > 新U高，需要补包，
            （1）主U状态和U高与设置值一致
         （2）从U的状态跟随主U。（3）从U的U高为0。
         （4）非主U非从U，U高设为1，状态为01（空闲）。
          将超出的部分置为空闲状态：FFFFFFFFFFFFFFFF0101
          2、旧U高 为空字符串，不需要补包
           （1）主U状态和U高与设置值一致。 （2）从U的状态跟随主U。
         （3）从U的U高为0. 3、旧U高 <= 新U高，不需要补包
          （1）主U状态和U高与设置值一致。（2）从U的状态跟随主U。
         （3）从U的U高为0。
       */
      //设置主U id、U高、状态

      Cabinet_info = new_id + uint8ToHexString(new_u_len) + uint8ToHexString(new_u_status);
      //设置从U id（全FF）、U高(00)、状态(与主U一致)
      uint8_t count = new_u_len;
      while (--count > 0) {
        Cabinet_info += "FFFFFFFFFFFFFFFF00" + uint8ToHexString(new_u_status);
      }
      //旧U高 > 新U 高，设置 非主U且非从U id（全FF）、U高（01）、状态（01）
      if (old_u_len > new_u_len) {
        uint8_t need_clean_bk = old_u_len - new_u_len;
        while (need_clean_bk-- > 0) {
          Cabinet_info += "FFFFFFFFFFFFFFFF0101";
        }
      }
    }
    drivers::codec::IntDoubleString val(Cabinet_info);
    int ret = brd->Control(spot_id, val);
    if (ret != 0) {
      // log
      return -1;
    }

    //回读机柜信息表
    for (auto& commmand : brd->read_commands_) {
      auto assetCmd = std::dynamic_pointer_cast<Command>(commmand);
      for (const auto& spot : assetCmd->spots_) {
        if (spot->standard_id == cmd->spots_[0]->standard_id) {
          assetCmd->skiped = false;
        }
      }
    }
    //写U高

    for (auto& wCmdKv : brd->cmdById_) {
      auto wCmd = std::dynamic_pointer_cast<AssetsCommand>(wCmdKv.second);

      if (wCmd->spots_.size() > 0 && wCmd->spots_[0]->standard_id == "3_210_0") {
        wCmd->SetULen(new_u_len);
        val = (int64_t)u_index;
        ret = brd->Control(wCmd->spots_[0]->resource_id, val);
        if (ret != 0) {
          Error("Write uLen:{} ,index:{} failed!", new_u_len, u_index);
        }

        return ret;
      }
    }
    // log 没找到测点
    Error("Can't find write command by standard_id:3_210_0");
    return -1;
  } while (0);

  return brd->Control(spot_id, value);
}