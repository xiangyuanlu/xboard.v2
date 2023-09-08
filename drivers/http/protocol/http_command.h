#pragma once

#include <command.h>

#include <string>

#include "http_packet.h"

class HttpCommand : public Command {
 public:
  HttpCommand(CommandType mode, const std::string &reqMethod, const std::string &reqPath, const std::string &ip,
              const int &port, const std::string &body, const std::string &check);  //手动构建的命令

  std::shared_ptr<ICommand> Clone(std::variant<int64_t, double, std::string> &args) override;

  int GetReqMethod();
  std::string GetReqPath();
  void UpdateReqParams(const std::string& spotId, unsigned char* buffer, int size);
  void ResetReqParams(const std::string& args);

 private:
};