#pragma once
#include <string>
#include <variant>

enum XbrotherStatus : unsigned char
{
  CommunicationError,
  Normal,
  StopCollect = 30
};

struct SpotValue
{
  std::string resource_id;
  std::variant<int64_t, double, std::string> value;
  XbrotherStatus status;
  uint64_t timestamp;
};
