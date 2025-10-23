#pragma once

#include <string>
#include <vector>

#include "pkg/boarddef/board_info.h"
#include "third_party/xpack/json.h"

namespace xbrother {
namespace resource {
class IBoardItem {
  public:
  IBoardItem() {}
  virtual ~IBoardItem() {}

  virtual std::string GetResourceID() = 0;
  virtual std::string GetName() = 0;
  virtual std::string GetBoardType() = 0;
  virtual int GetIsCollect() = 0;
  virtual int GetLimitInterval() = 0;
  virtual std::string GetProtocol() = 0;
  virtual std::string GetTransfer() = 0;
  virtual std::string GetStatusRule() = 0;
  virtual bool GetVirtual() = 0;
  virtual std::string GetDeviceID() = 0;
};

// BoardItem格式转换成BoardInfo格式
int BoardItemToBoardInfo(const std::shared_ptr<IBoardItem> &board, BoardInfo &boardInfo);

class IBoardItems {
  public:
  IBoardItems() {}
  virtual ~IBoardItems() {}

  virtual void GetBoardItems(std::vector<std::shared_ptr<IBoardItem>> &items) = 0;
};

class IResource {
  public:
  IResource() {}

  virtual ~IResource() {}

  //初始化
  virtual int Init(const std::unordered_map<std::string, std::string> &params) = 0;
  virtual int Init(const std::string &path, const std::string &ip, int port, int retry_times, int timeout, int per_count, const std::string &list_uri,
                   const std::string &info_uri, const std::string &count_uri) = 0;

  //根据测点ID获取CMDB配置
  virtual std::shared_ptr<IBoardItem> QueryBoardByResourceID(const std::string &resourceID) = 0;

  //获取所有测点的CMDB配置
  virtual int GetAllBoards(std::shared_ptr<IBoardItems> &items) = 0;

  //添加板卡设备
  virtual void AddBoard(IBoardItem &info) = 0;

  //删除板卡设备
  virtual void DelBoard(const std::string &resource_id) = 0;
};

struct BoardItem : public IBoardItem {
  BoardItem();
  explicit BoardItem(IBoardItem &item);
  ~BoardItem() override;
  std::string GetResourceID() override;
  std::string GetName() override;
  std::string GetBoardType() override;
  std::string GetProtocol() override;
  int GetIsCollect() override;
  int GetLimitInterval() override;
  std::string GetTransfer() override;
  std::string GetStatusRule() override;
  bool GetVirtual() override;
  std::string GetDeviceID() override;
  std::string resource_id;  //设备测点ID
  std::string name;         //设备名
  std::string board_type;   //设备类型
  int is_collect;           //采集状态
  int limit_interval;       //命令间隔
  std::string protocol;     //协议类型
  std::string transfer;     // IO参数
  std::string status_rule;  //中断策略规则
  std::string device_id;  //设备ID
  XPACK(O(resource_id, device_id, name, board_type, is_collect, limit_interval, protocol, transfer, status_rule));
};

struct BoardItems : public IBoardItems {
  BoardItems();
  ~BoardItems() override;
  void GetBoardItems(std::vector<std::shared_ptr<IBoardItem>> &items) override;

  std::vector<BoardItem> boards;  //设备列表

  XPACK(O(boards));
};

struct BoardItem4KE : public IBoardItem {
  BoardItem4KE();
  explicit BoardItem4KE(IBoardItem &item);
  ~BoardItem4KE() override;
  std::string GetResourceID() override;
  std::string GetName() override;
  std::string GetBoardType() override;
  std::string GetProtocol() override;
  int GetIsCollect() override;
  int GetLimitInterval() override;
  std::string GetTransfer() override;
  std::string GetStatusRule() override;
  bool GetVirtual() override;
  std::string GetDeviceID() override;
  std::string resource_id;  //设备测点ID
  std::string name;         //设备名
  std::string board_type;   //设备类型
  int is_collect;           //采集状态
  int limit_interval;       //命令间隔
  std::string protocol;     //协议类型
  std::string transfer;     // IO参数
  std::string status_rule;  //中断策略规则
  bool is_virtual = false;  //虚拟设备标志
  XPACK(O(resource_id, name), A(board_type, "device_type"), O(is_collect, limit_interval, protocol, transfer, status_rule),
        A(is_virtual, "is_simulated"));  //兼容KE上CMDB返回格式
};

struct BoardItems4KE : public IBoardItems {
  BoardItems4KE();
  ~BoardItems4KE() override;
  void GetBoardItems(std::vector<std::shared_ptr<IBoardItem>> &items) override;

  std::vector<BoardItem4KE> boards;  //设备列表

  XPACK(A(boards, "devices"));  //兼容KE上CMDB返回格式
};

}  // namespace resource
}  // namespace xbrother
