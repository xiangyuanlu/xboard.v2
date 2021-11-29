//
// Created by zhangyongchang on 2019/12/9.
//

#ifndef XBROTHER_NORTH_H
#define XBROTHER_NORTH_H

#include <unordered_map>
#include <memory>
#include <string>

namespace xbrother {

class IUpdateValue {
  public:
    IUpdateValue() {};

    virtual ~IUpdateValue() {};

    virtual bool Update(const std::string &resource_id, const std::string &value) = 0;
};

class INorth {
  public:
    INorth() {};

    virtual ~INorth() {};

    virtual std::string Name() = 0;

    virtual bool Init(const std::unordered_map<std::string, std::string> &params,
                      const std::shared_ptr<IUpdateValue> &set_value_handler) = 0;

    virtual bool Start() = 0;

    virtual void Stop() = 0;

    virtual bool UpdateValue(const std::string &resource_id, const std::string &value) = 0;
};

} //xbrother
#endif //XBROTHER_NORTH_H
