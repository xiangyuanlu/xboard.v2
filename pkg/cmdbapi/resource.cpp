#include "pkg/cmdbapi/resource.h"

#include "pkg/error/error_code.h"
#include "pkg/util/strings/x_split.h"

namespace xbrother {
namespace resource {

int BoardItemToBoardInfo(const std::shared_ptr<IBoardItem> &board, BoardInfo &boardInfo) {
  //获取设备的协议类型
  std::unordered_map<std::string, std::string> protocol_param;
  util::SplitStringToMap(board->GetProtocol(), ";", "=", protocol_param);
  auto it = protocol_param.find("protocol");
  if (it == protocol_param.end()) {
    return PARAMS_ERROR;
  }

  //获取设备的通讯中断规则
  std::unordered_map<std::string, std::string> status_rule_param;
  util::SplitStringToMap(board->GetStatusRule(), ";", "=", status_rule_param);
  auto it2 = status_rule_param.find("status_rule");
  if (it2 == status_rule_param.end()) {
    return PARAMS_ERROR;
  }

  // CMDB设备配置信息转成Agent内部结构
  boardInfo.resource_id = board->GetResourceID();
  boardInfo.name = board->GetName();
  boardInfo.board_type = board->GetBoardType();
  boardInfo.is_template_board = true;
  boardInfo.limit_interval = board->GetLimitInterval();
  boardInfo.is_collect = board->GetIsCollect() != 0;
  // boardInfo.driver = conf->plugin;  //driver字段无法从CMDB获取，尴尬！
  //判断是否虚拟设备,KE新增字段中获取
  if (board->GetVirtual()) {
    boardInfo.protocol = "virtual";
  } else {
    boardInfo.protocol = it->second;
  }

  boardInfo.protocol_param = board->GetProtocol();
  boardInfo.transfer_param = board->GetTransfer();
  boardInfo.rule = (InterruptRule)atoi(it2->second.c_str());
  boardInfo.interrupt_rule_param = board->GetStatusRule();

  return SUCCESS_X;
}

BoardItem::BoardItem() {}
BoardItem::BoardItem(IBoardItem &item) {
  resource_id = item.GetResourceID();
  name = item.GetName();
  board_type = item.GetBoardType();
  protocol = item.GetProtocol();
  is_collect = item.GetIsCollect();
  limit_interval = item.GetLimitInterval();
  transfer = item.GetTransfer();
  status_rule = item.GetStatusRule();
}
BoardItem::~BoardItem() {}
std::string BoardItem::GetResourceID() { return resource_id; }
std::string BoardItem::GetName() { return name; }
std::string BoardItem::GetBoardType() { return board_type; }
std::string BoardItem::GetProtocol() { return protocol; }
int BoardItem::GetIsCollect() { return is_collect; }
int BoardItem::GetLimitInterval() { return limit_interval; }
std::string BoardItem::GetTransfer() { return transfer; }
std::string BoardItem::GetStatusRule() { return status_rule; }
bool BoardItem::GetVirtual() { return false; }
std::string BoardItem::GetDeviceID() { return device_id; }
BoardItems::BoardItems() {}
BoardItems::~BoardItems() {}
void BoardItems::GetBoardItems(std::vector<std::shared_ptr<IBoardItem>> &items) {
  size_t size = boards.size();
  items.reserve(size);
  for (size_t i = 0; i < size; ++i) {
    items.push_back(std::make_shared<BoardItem>(boards[i]));
  }
}

BoardItem4KE::BoardItem4KE() {}
BoardItem4KE::BoardItem4KE(IBoardItem &item) {
  resource_id = item.GetResourceID();
  name = item.GetName();
  board_type = item.GetBoardType();
  protocol = item.GetProtocol();
  is_collect = item.GetIsCollect();
  limit_interval = item.GetLimitInterval();
  transfer = item.GetTransfer();
  status_rule = item.GetStatusRule();
}
BoardItem4KE::~BoardItem4KE() {}
std::string BoardItem4KE::GetResourceID() { return resource_id; }
std::string BoardItem4KE::GetName() { return name; }
std::string BoardItem4KE::GetBoardType() { return board_type; }
std::string BoardItem4KE::GetProtocol() { return protocol; }
int BoardItem4KE::GetIsCollect() { return is_collect; }
int BoardItem4KE::GetLimitInterval() { return limit_interval; }
std::string BoardItem4KE::GetTransfer() { return transfer; }
std::string BoardItem4KE::GetStatusRule() { return status_rule; }
bool BoardItem4KE::GetVirtual() { return is_virtual; }
std::string BoardItem4KE::GetDeviceID() { return resource_id; }
BoardItems4KE::BoardItems4KE() {}
BoardItems4KE::~BoardItems4KE() {}
void BoardItems4KE::GetBoardItems(std::vector<std::shared_ptr<IBoardItem>> &items) {
  size_t size = boards.size();
  items.reserve(size);
  for (size_t i = 0; i < size; ++i) {
    items.push_back(std::make_shared<BoardItem4KE>(boards[i]));
  }
}

}  // namespace resource
}  // namespace xbrother
