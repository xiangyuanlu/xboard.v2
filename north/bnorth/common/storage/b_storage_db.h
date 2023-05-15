#pragma once
#include <deque>
#include<unordered_map>
#include <string>
#include <vector>

    namespace xbrother {
namespace xboard {

class IStorageOptionDB {
 public:
  IStorageOptionDB() {}

  virtual ~IStorageOptionDB() {}

  virtual int Init(const std::string &conf) = 0;

  virtual int AddStorage(const std::string &reid, const std::string &rule) = 0;

  virtual int DelStorage(const std::string &reid) = 0;

  virtual int UpdateStorage(const std::string &reid, const std::string &rule) = 0;

  virtual int GetStorage(const std::string &reid, std::string &rules) = 0;

  virtual int GetAllStorage(std::unordered_map<std::string, std::string> &allRule) = 0;

  virtual int DelAll() = 0;
};

}  // namespace xboard
}  // namespace xbrother
