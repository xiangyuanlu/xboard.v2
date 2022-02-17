#include <gtest/gtest.h>
#include <spdlog/spdlog.h>

#include <chrono>
#include <iostream>

#include "../codec_manager.h"
using namespace drivers::codec;
TEST(testCase, test1) {
  uint8_t buff[8] = {0x10, 0x01, 0x01, 0x01};
  CodecParam codeparam;
  codeparam.count = 2;
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = codecmanager::GetInstance().GetDecode("UBInt8");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 0x10);
}
using namespace drivers::codec;
int main(int argc, char **argv) {
  testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();

  // drivers::codec::codecmanager::GetInstance();
  // uint8_t buff[8] = {0xFF, 0XFF, 0xFF, 0XFF, 0xFF, 0XFF, 0xFF, 0xaa};
  // drivers::codec::CodecParam param;
  // param.count = 8;
  // param.offset = 7;
  // drivers::codec::IntDoubleString value;
  // auto start = std::chrono::system_clock::now();
  // for (int i = 0; i < 1; i++) {
  //   auto func1 = drivers::codec::codecmanager::GetInstance().GetDecode("BitField(1,5)");

  //   func1(buff, param, value);

  //   auto end = std::chrono::system_clock::now();
  //   auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
  //   std::cout << double(duration.count()) * std::chrono::microseconds::period::num /
  //   std::chrono::microseconds::period::den << std::endl;
}