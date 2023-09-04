#pragma once

#include <string>
#include <map>

#include <command.h>

class HttpDacHandler{
public:
  static int Exec(const std::string& board_id, const std::string& url, const std::string& params, std::string& result);
};