#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include <memory>
#include <string>

namespace xbrother {
namespace resource {
class IBoardItem {
  public:
    IBoardItem() {};

    virtual ~IBoardItem() {};

    virtual std::string ResourceID() = 0;

    virtual std::string Transfer() = 0;

    virtual bool IsCollect() = 0;

    virtual bool IsDeleted() = 0;

    virtual std::string Protocol() = 0;

    virtual std::string GetInfoByKey(const std::string key) = 0;
};

typedef std::vector<std::shared_ptr<IBoardItem>> BoardItems;

class IResource {
  private:
    /* data */
  public:
    IResource() {};

    virtual ~IResource() {};

    virtual std::shared_ptr<IBoardItem> QueryBoardByResourceID(const std::string &resourceID) = 0;

    virtual bool GetAllBoards(BoardItems &items) = 0;

    virtual void AddBoard(const std::unordered_map<std::string, std::string> &info) = 0;

    virtual void DelBoard(const std::string &resource_id) = 0;
};

IResource *CreateResource(std::unordered_map<std::string, std::string> &params);
} // namespace resource
} // namespace xbrother