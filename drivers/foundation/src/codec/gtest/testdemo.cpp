#include <gtest/gtest.h>
#include <spdlog/spdlog.h>

#include <chrono>
#include <iostream>

#include "../codec_manager.h"
using namespace drivers::codec;
TEST(testCase, test1) {
  // uint8_t buff[8] = {0x10, 0x01, 0x01, 0x01};
  CodecParam codeparam;
  codeparam.count = 2;
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = codecmanager::GetInstance().GetDecode("JsonInt");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 0x10);
}
using namespace drivers::codec;
int main(int argc, char **argv) {
  testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}