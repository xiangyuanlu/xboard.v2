#include "modbus_spots_commands_builder.h"
#include "./protocol/modbus_rtu_packet.h"
#include "spot_build.h"
#include <algorithm>

using namespace std;
using namespace xbrother;

const int MAX_REGISTER_COUNT = 127;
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

int getCodeLen(int code, uint32_t begin_registry, uint32_t end_registry)
{
  if (code == 0x03 || code == 0x04 || code == 0x10)
  {
    return (end_registry - begin_registry + 1) * 2;
  }
  if (code == 0x01 || code == 0x02 || code == 0x0F)
  {
    if ((end_registry - begin_registry + 1) % 8 == 0)
    {
      return (end_registry - begin_registry + 1) / 8;
    }
    return (end_registry - begin_registry + 1) / 8 + 1;
  }
  return 0;
}

int getExpectLen(string pro, int code, uint32_t begin_registry, uint32_t end_registry)
{
  if (code == 0x01 || code == 0x02 || code == 0x03 || code == 0x04)
  {
    if (pro == "modbusRTU")
    {
      return 5 + getCodeLen(code, begin_registry, end_registry);
    }
    if (pro == "modbusRTU_HALF")
    {
      return 5 + (getCodeLen(code, begin_registry, end_registry) / 2);
    }
    if (pro == "modbusRTU_PDU")
    {
      return 6 + getCodeLen(code, begin_registry, end_registry);
    }
    if (pro == "modbusASCII")
    {
      return 11 + getCodeLen(code, begin_registry, end_registry) * 2;
    }
    if (pro == "modbusTCP")
    {
      return 9 + getCodeLen(code, begin_registry, end_registry);
    }
    return 5 + getCodeLen(code, begin_registry, end_registry);
  }
  return -1;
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
      case 0x01:
      case 0x02:
      case 0x03:
      case 0x04:
      {
        auto req = make_shared<ModbusRtuReadSendPacket>();
        req->start_reg = atoi(cmds[i][1].c_str());
        req->reg_size = abs(atoi(cmds[i][2].c_str()) - req->start_reg + 1);
        req->addr = addr;
        req->code = code;
        req->check_func = GetCheckFunc("crc16modbus");
        cmdPtr->request_ = req;

        auto resp = make_shared<ModbusRtuReadRecvPacket>();
        resp->check_func = GetCheckFunc("crc16modbus");
        cmdPtr->response_ = resp;
      }
      break;

      case 0x05:
      case 0x06:
      {
        auto req = make_shared<ModbusRtuWriteSendPacket>();
        cmdPtr->request_ = req;

        auto resp = make_shared<ModbusRtuWriteRecvPacket>();
        cmdPtr->response_ = resp;
      }
      break;

      case 0x0F: // 0x0F
      case 0x10: // 0x10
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

bool ModbusSpotsCommands::buildBoardBaseInfo(std::shared_ptr<BoardTemplate> templateinfo,
                                             std::shared_ptr<Board> board)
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
      return false;
    }
    board->board_info_->protocol = templateinfo->baseInfo_.at("protocol");
  }
  return true;
}

int ModbusSpotsCommands::BuildSpotsCommands(
    std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board)
{
  buildBoardBaseInfo(templateinfo, board);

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

  struct templateSpot
  {
    int start_reg;
    int end_reg;
    int reg_size;
    int priority;
    shared_ptr<Spot> spot_ptr;
  };

  map<int, vector<templateSpot>> code_group;
  // 2,读取测点并分组命令,填充解析函数和解析参数，校验测点合法性
  for (int i = 0; i < templateinfo->readSpot_.size(); i++)
  {
    auto spot = make_shared<Spot>();
    // build base spot info
    SpotBuilderHelper::BuildSpot(templateinfo->readSpot_[i], templateinfo->readH_, spot);

    string parseFunc = templateinfo->GetReadSpotPropertyValue(i, label::Label_ParseFunc); // 解析函数
    string transform = templateinfo->GetReadSpotPropertyValue(i, label::Label_Transform); // 变比
    double d = atof(transform.c_str());

    string transformFunc = templateinfo->GetReadSpotPropertyValue(i, label::Label_TransformFunc); // 转换函数

    spot->spot_parser_ = std::make_shared<BinarySpotParser>(parseFunc, transformFunc, d);

    //根据测点的code值，判断是否已经有命令，如果没有，则新建命令信息

    string func_code = templateinfo->GetReadSpotPropertyValue(i, label::Label_FunctionCode); // 功能码
    int code = 0;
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

    string reg_code = templateinfo->GetReadSpotPropertyValue(i, label::Label_REG_Code); // 寄存器
    uint32_t start_reg = 0;
    uint32_t end_reg = 0;
    if (reg_code.find("-") != string::npos)
    {
      start_reg = atoi(reg_code.substr(0, reg_code.find("-")).c_str());
      end_reg = atoi(reg_code.substr(reg_code.find("-") + 1).c_str());
    }
    else
    {
      start_reg = atoi(reg_code.c_str());
      end_reg = start_reg;
    }

    string bit_place = templateinfo->GetReadSpotPropertyValue(i, label::Label_Bit_Place); // bit 位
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
      if (request == nullptr || request->code != code || (start_reg < request->start_reg) ||
          (start_reg > (request->start_reg + request->reg_size - 1)))
      {
        continue;
      }
      spot->code_param.offset = getExpectLen(board->board_info_->protocol, code, request->start_reg, start_reg - 1);
      spot->code_param.count = getCodeLen(code, start_reg, end_reg);
      cmd->spots_.push_back(spot);
      is_find_cmd = true;
      break;
    }

    if (!is_find_cmd)
    {
      templateSpot t_spot;
      t_spot.spot_ptr = spot;
      t_spot.start_reg = start_reg;
      t_spot.end_reg = end_reg;
      t_spot.reg_size = end_reg - start_reg + 1;
      code_group[code].push_back(t_spot);
    }
  }

  int maxCount = MAX_REGISTER_COUNT;
  if (templateinfo->baseInfo_.find("command_max_register") != templateinfo->baseInfo_.end())
  {
    maxCount = atoi(templateinfo->baseInfo_.at("command_max_register").c_str());
  }

  if (maxCount < 1)
  {
    maxCount = MAX_REGISTER_COUNT;
  }

  // 读测点构建完毕
  for (auto &item : code_group)
  {
    if (item.second.empty())
      continue;

    std::sort(item.second.begin(), item.second.end(),
              [](const templateSpot &a, const templateSpot &b)
              {
                return a.start_reg < b.start_reg;
              });

    int code = item.first;
    //考虑特殊情况：1,01和02功能吗 count 可以为240*8；2,01和02功能码一个寄存器一个字节；3,03和04功能码4个字节一个寄存器
    int code_max_count = maxCount;
    if (code == 0x01 || code == 0x02)
    {
      if (code_max_count > 1920)
      {
        code_max_count = 1920;
      }
    }
    else if (code_max_count > MAX_REGISTER_COUNT)
    {
      code_max_count = MAX_REGISTER_COUNT;
    }

    std::shared_ptr<Command> cmd_ptr = nullptr;
    shared_ptr<ModbusReadSendPacket> req = nullptr;

    for (int i = 0; i < item.second.size(); i++)
    {
      auto temp_spot = item.second[i];
      if (cmd_ptr == nullptr || (req->reg_size + temp_spot.reg_size) >= code_max_count ||
          (req->start_reg + req->reg_size) != temp_spot.start_reg)
      {
        if (cmd_ptr != nullptr)
        { // 寄存器超出范围，或不连续。将原命令添加的到命令表，重新创建命令
          cmd_ptr->id_ = board->read_commands_.size();
          board->read_commands_.push_back(cmd_ptr);
        }
        else
        {
          cmd_ptr = make_shared<Command>();
          cmd_ptr->command_type_ = ReadCommand;
          req = nullptr;
        }

        if (board->board_info_->protocol == "modbusRTU")
        {
          req = make_shared<ModbusRtuReadSendPacket>();

          temp_spot.spot_ptr->code_param.offset = getExpectLen(board->board_info_->protocol, code, 0, -1);
          temp_spot.spot_ptr->code_param.count = getCodeLen(code, temp_spot.start_reg, temp_spot.end_reg);

          req->start_reg = temp_spot.start_reg;
          req->reg_size = temp_spot.reg_size;
          req->addr = addr;
          req->code = code;
          req->check_func = GetCheckFunc("crc16modbus");
          cmd_ptr->request_ = req;

          auto resp = make_shared<ModbusRtuReadRecvPacket>();
          resp->check_func = GetCheckFunc("crc16modbus");
          cmd_ptr->response_ = resp;
        }
        cmd_ptr->spots_.push_back(temp_spot.spot_ptr);
        continue;
      }

      if (temp_spot.start_reg >= req->start_reg &&
          temp_spot.end_reg <= (req->start_reg + req->reg_size - 1))
      { // 寄存器已包含，直接添加不再增加计数
        cmd_ptr->spots_.push_back(temp_spot.spot_ptr);
        temp_spot.spot_ptr->code_param.offset = getExpectLen(board->board_info_->protocol,
                                                             code, req->start_reg, req->start_reg + req->reg_size - 1);
        temp_spot.spot_ptr->code_param.count = getCodeLen(code, temp_spot.start_reg, temp_spot.end_reg);
        continue;
      }

      temp_spot.spot_ptr->code_param.offset = getExpectLen(board->board_info_->protocol,
                                                           code, req->start_reg, req->start_reg + req->reg_size - 1);
      temp_spot.spot_ptr->code_param.count = getCodeLen(code, temp_spot.start_reg, temp_spot.end_reg);
      cmd_ptr->spots_.push_back(temp_spot.spot_ptr);
      req->reg_size += temp_spot.reg_size;
    }
  }

  // 2,写测点并生成对应命令,校验测点合法性
  for (int i = 0; i < templateinfo->writeSpot_.size(); i++)
  {
    auto spot = make_shared<Spot>();
    // build base spot info
    SpotBuilderHelper::BuildSpot(templateinfo->writeSpot_[i], templateinfo->writeH_, spot);

    string parseFunc = templateinfo->GetWriteSpotPropertyValue(i, label::Label_ParseFunc); // 解析函数
    string transform = templateinfo->GetWriteSpotPropertyValue(i, label::Label_Transform); // 变比
    double d = atof(transform.c_str());

    string transformFunc = templateinfo->GetWriteSpotPropertyValue(i, label::Label_TransformFunc); // 转换函数
    spot->spot_parser_ = std::make_shared<BinarySpotParser>(parseFunc, transformFunc, d);

    string func_code = templateinfo->GetWriteSpotPropertyValue(i, label::Label_FunctionCode); // 功能码
    int code = 0;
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

    string reg_code = templateinfo->GetWriteSpotPropertyValue(i, label::Label_REG_Code); // 寄存器
    uint32_t start_reg = 0;
    uint32_t end_reg = 0;
    if (reg_code.find("-") != string::npos)
    {
      start_reg = atoi(reg_code.substr(0, reg_code.find("-")).c_str());
      end_reg = atoi(reg_code.substr(reg_code.find("-") + 1).c_str());
    }
    else
    {
      start_reg = atoi(reg_code.c_str());
      end_reg = start_reg;
    }

    std::shared_ptr<Command> cmd_ptr = nullptr;
    shared_ptr<ModbusRtuWriteSendPacket> req = nullptr;

    cmd_ptr = make_shared<Command>();
    cmd_ptr->command_type_ = WriteCommand;

    if (board->board_info_->protocol == "modbusRTU")
    {
      req = make_shared<ModbusRtuWriteSendPacket>();

      spot->code_param.offset = getExpectLen(board->board_info_->protocol, code, 0, -1);
      spot->code_param.count = getCodeLen(code, start_reg, end_reg);

      req->start_reg = start_reg;
      req->reg_size = end_reg - start_reg + 1;
      req->addr = addr;
      req->code = code;
      req->check_func = GetCheckFunc("crc16modbus");
      cmd_ptr->request_ = req;

      auto resp = make_shared<ModbusRtuWriteRecvPacket>();
      resp->check_func = GetCheckFunc("crc16modbus");
      cmd_ptr->response_ = resp;
    }
    cmd_ptr->spots_.push_back(spot);
    board->write_commands_.push_back(cmd_ptr);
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