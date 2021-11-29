//
// Created by zhangyongchang on 2020/3/4.
//

#ifndef XBOARD_STORE_FILE_H
#define XBOARD_STORE_FILE_H

#include <mutex>

#include "Poco/JSON/Parser.h"

#include "strategy_info.h"

#define MAX_STRATEGY_COUNT 20

namespace xbrother {
namespace strategy {
class StoreFile : public IStrategyStore {
  public:
    StoreFile();

    ~StoreFile() override;

    bool Init(const std::unordered_map<std::string, std::string> &params) override;

    bool Add(std::shared_ptr<StrategyInfoDB> info, std::string &error) override;

    bool Update(const std::string &name, std::shared_ptr<StrategyInfoDB> info, std::string &error) override;

    bool Delete(const std::string &name, std::string &error) override;

    bool GetAll(std::vector<std::shared_ptr<StrategyInfoDB>> &info_list, std::string &error) override;

    std::shared_ptr<StrategyInfoDB> GetByName(const std::string &name, std::string &error) override;

    void Store() override;

  private:
    std::string file_path_;
    std::mutex lock_;
    std::vector<std::shared_ptr<StrategyInfoDB>> list_;

    bool store(std::string &error);

    void load();

    std::shared_ptr<StrategyGroupDB> make_group(const Poco::JSON::Object &g);
};
} //strategy
} //xbrother

#endif //XBOARD_STORE_FILE_H
