#pragma once
#include <chrono>
#include <functional>
#include <iomanip>
#include <random>
#include <sstream>
#include <string>

namespace Guid {
std::string MakeGuid() {
  std::stringstream stream;
  auto random = std::chrono::system_clock::now().time_since_epoch().count();
  std::mt19937 seed_engine(random);
  std::uniform_int_distribution<std::size_t> random_gen;
  std::size_t value = random_gen(seed_engine);
  stream << std::hex << value;
  std::string guid = stream.str();
  return guid;
}
}  // namespace Guid