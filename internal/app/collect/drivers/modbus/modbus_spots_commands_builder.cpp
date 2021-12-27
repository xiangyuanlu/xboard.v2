#include "modbus_spots_commands_builder.h"

#include "../pkg/spot_build.h"
#include "./protocol/modbus_rtu_packet.h"

using namespace std;
using namespace xbrother;

void SplitString(const std::string &src, char delimiter, bool oneFlag, std::vector<std::string> &v)
{
  std::string::size_type pos1, pos2;
  size_t len = src.length();
  pos2 = src.find(delimiter);
  if (std::string::npos == pos2)
  {
    v.push_back(src);
    return;
  }
  pos1 = 0;
  while (std::string::npos != pos2)
  {
    v.emplace_back(src.substr(pos1, pos2 - pos1));
    pos1 = pos2 + 1;
    if (oneFlag)
    {
      break;
    }
    pos2 = src.find(delimiter, pos1);
  }
  if (pos1 != len)
  {
    v.emplace_back(src.substr(pos1));
  }
}

void SplitStringToMap(const std::string &src, char first, char second, std::unordered_map<std::string, std::string> &kv)
{
  std::vector<std::string> split_first, split_second;

  SplitString(src, first, false, split_first);
  for (auto &i : split_first)
  {
    if (!split_second.empty())
    {
      split_second.erase(split_second.begin(), split_second.end());
    }
    SplitString(i, second, true, split_second);
    if (split_second.size() == 1)
    {
      kv[i] = split_second[0];
    }
    else if (split_second.size() == 2)
    {
      kv[split_second[0]] = split_second[1];
    }
  }
}

//解析命令sheet页数据
bool ModbusSpotsCommands::parseCommand(
    int addr, std::string protocol,
    const std::vector<std::vector<std::string>> &cmds,
    std::list<std::shared_ptr<Command>> &commands)
{
  for (unsigned int i = 0; i < cmds.size(); i++)
  {
    // check data format
    if (cmds[i].size() < 3)
    {
      continue;
    }
    if (cmds[i][0].empty() || cmds[i][1].empty())
    {
      continue;
    }

    std::shared_ptr<Command> cmdPtr = make_shared<Command>();
    cmdPtr->id_ = i;
    cmdPtr->command_type_ = ReadCommand;

    if (protocol == "modbusRTU")
    {
      unsigned int code = 0;
      if (cmds[i][0].size() == 1)
      {
        code = atoi(cmds[i][0].c_str());
      }
      else if (cmds[i][0].size() == 2)
      {
        // hex string to int
        sscanf(cmds[i][0].c_str(), "%x", &code);
      }

      switch (code)
      {
      case 1:
      case 2:
      case 3:
      case 4:
      {
        auto req = make_shared<ModbusRtuReadSendPacket>();
        req->start_reg = atoi(cmds[i][1].c_str());
        req->reg_size = abs(atoi(cmds[i][2].c_str()) - atoi(cmds[i][1].c_str()));
        req->addr = addr;
        req->code = code;
        req->check_func = GetCheckFunc("crc16modbus");
        cmdPtr->request_ = req;

        auto resp = make_shared<ModbusRtuReadRecvPacket>();
        resp->check_func = GetCheckFunc("crc16modbus");
        cmdPtr->response_ = resp;
      }
      break;

      case 5:
      case 6:
      {
        auto req = make_shared<ModbusRtuWriteSendPacket>();
        cmdPtr->request_ = req;

        auto resp = make_shared<ModbusRtuWriteRecvPacket>();
        cmdPtr->response_ = resp;
      }
      break;

      case 15: // 0x0F
      case 16: // 0x10
      {
        auto req = make_shared<ModbusRtuDigitWriteSendPacket>();
        cmdPtr->request_ = req;

        auto resp = make_shared<ModbusRtuDigitWriteRecvPacket>();
        cmdPtr->response_ = resp;
      }
      break;

      default:
        continue; // ?
        break;
      }
    }
    else if (protocol == "modbusTCP")
    {
      /* code */
    }

    commands.push_back(cmdPtr);
  }
  return true;
}

int ModbusSpotsCommands::BuildSpotsCommands(
    std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board)
{
  board->retry_times_ = 1;
  board->is_capture_packet_ = false;
  // 读取基本信息，根据 协议名称使用不同的构建方式，构建测点和命令
  if (templateinfo->baseInfo_.find("retry_times") != templateinfo->baseInfo_.end())
  {
    board->retry_times_ = atoi(templateinfo->baseInfo_.at("retry_times").c_str()) & 0x7F;
  }

  // check protocol
  if (board->board_info_->protocol == "")
  {
    if (templateinfo->baseInfo_.find("protocol") == templateinfo->baseInfo_.end())
    {
      return -1;
    }
    board->board_info_->protocol = templateinfo->baseInfo_.at("protocol");
  }

  // 根据protocol_param 分割出addr
  unordered_map<string, string> paramMap;
  SplitStringToMap(board->board_info_->protocol_param, ';', '=', paramMap);
  if (paramMap.find("addr") == paramMap.end())
  {
    return -1;
  }
  int addr = atoi(paramMap["addr"].c_str());

  // 1,手动分组信息
  parseCommand(addr, board->board_info_->protocol, templateinfo->command_, board->read_commands_);

  auto getValue = [&](const string &labelName, std::vector<std::string> &property, string &value)
  {
    try
    {
      auto index = templateinfo->readH_.at(labelName);
      if (index <= property.size())
      {
        value = property[index];
        return true;
      }
      return false;
    }
    catch (std::out_of_range)
    {
      return false;
    }
  };

  struct templateSpot
  {
    int registry;
    int count;
    int priority;
    shared_ptr<Spot> spot_ptr;
  };

  map<string, list<templateSpot>> code_group;
  // 2,读取测点并分组命令,填充解析函数和解析参数，校验测点合法性
  for (int i = 0; i < templateinfo->readSpot_.size(); i++)
  {
    auto spot = make_shared<Spot>();
    // build base spot info
    SpotBuilderHelper::BuildSpot(templateinfo->readSpot_[i], templateinfo->readH_, spot);

    string parseFunc = ""; // 解析函数
    getValue(label::Label_ParseFunc, templateinfo->readSpot_[i], parseFunc);

    string transform = ""; // 变比
    getValue(label::Label_Transform, templateinfo->readSpot_[i], transform);
    double d = atof(transform.c_str());

    string transformFunc = ""; // 解析函数
    getValue(label::Label_TransformFunc, templateinfo->readSpot_[i], transformFunc);

    auto spot_parser = std::make_shared<BinarySpotParser>(parseFunc, transformFunc, d);
    spot->spot_parser_ = spot_parser;

    //根据测点的code值，判断是否已经有命令，如果没有，则新建命令信息

    string func_code = ""; // 功能码
    getValue(label::Label_FunctionCode, templateinfo->readSpot_[i], func_code);
    unsigned int code = 0;
    if (func_code.size() == 1)
    {
      code = atoi(func_code.c_str());
    }
    else if (func_code.size() == 2)
    {
      // hex string to int
      sscanf(func_code.c_str(), "%x", &code);
    }
    else
    { // 存在其他情况 TODO
    }

    string reg_code = ""; // 寄存器
    getValue(label::Label_REG_Code, templateinfo->readSpot_[i], reg_code);
    uint32_t begin_reg = 0;
    uint32_t end_reg = 0;
    if (reg_code.find("-") != string::npos)
    {
      begin_reg = atoi(reg_code.substr(0, reg_code.find("-")).c_str());
      end_reg = atoi(reg_code.substr(reg_code.find("-") + 1).c_str());
    }
    else
    {
      begin_reg = atoi(reg_code.c_str());
      end_reg = begin_reg;
    }

    string bit_place = ""; // bit 位
    getValue(label::Label_Bit_Place, templateinfo->readSpot_[i], bit_place);
    if (bit_place != "")
    {
      spot->code_param.bitcount = 1;
      spot->code_param.bitoffset = atoi(bit_place.c_str());
    }
    else
    {
      spot->code_param.bitcount = 0;
      spot->code_param.bitoffset = 0;
    }

    bool is_find_cmd = false;
    for (auto &cmd : board->read_commands_)
    {
      auto request = dynamic_pointer_cast<ModbusReadSendPacket>(cmd->request_);
      if (request == nullptr || request->code != code || (begin_reg < request->start_reg) ||
          (begin_reg > (request->start_reg + request->reg_size - 1)))
      {
        continue;
      }
      cmd->spots_.push_back(spot);
      is_find_cmd = true;
      break;
    }

    if (!is_find_cmd)
    {
      templateSpot t_spot;
      t_spot.spot_ptr = spot;
      code_group[func_code].push_back(t_spot);
    }

    // 测点构建完毕
  }

  // 2,写测点并生成对应命令,校验测点合法性
  for (int i = 0; i < templateinfo->writeSpot_.size(); i++)
  {
  }
  return 0;
}

bool ModbusSpotsCommands::validateSpotInfo(Spot &spot)
{
  if (spot.id < 1)
  {
    return false;
  }
  if (!spot.isDisplay)
  {
    return false;
  }
  // if (spot.GetValue(label::Label_FunctionCode).empty()) {
  //   Errorf("validateSpotInfo fail: function code empty");
  //   return false;
  // }
  return true;
}