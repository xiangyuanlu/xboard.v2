#include <spdlog/spdlog.h>

#include <chrono>
#include <iostream>

#include "../codec_manager.h"

using namespace drivers::codec;
int main() {
  drivers::codec::codecmanager::GetInstance().Init();
  // auto func1 = drivers::codec::codecmanager::GetInstance().GetDecode("BitField(1,5)");
  // if (func1 == nullptr) {
  //   std::cout << "null!" << std::endl;
  //   return 0;
  // }
  uint8_t buff[8] = {0xFF, 0XFF, 0xFF, 0XFF, 0xFF, 0XFF, 0xFF, 0xaa};
  drivers::codec::CodecParam param;
  param.count = 8;
  param.offset = 7;
  drivers::codec::IntDoubleString value;
  auto start = std::chrono::system_clock::now();
  for (int i = 0; i < 1; i++) {
    auto func1 = drivers::codec::codecmanager::GetInstance().GetDecode("BitField(1,5)");
    // auto func2 = drivers::codec::codecmanager::GetInstance().GetDecode("BitField(0,6)");
    // auto func3 = drivers::codec::codecmanager::GetInstance().GetDecode("UBInt8");
    func1(buff, param, value);
    // std::cout << std::get<0>(value) << std::endl;
    // // // std::cout << std::get<0>(value) << std::endl;
    // // // std::cout << &func1 << std::endl;
    // func2(buff, param, value);
    // std::cout << std::get<0>(value) << std::endl;
    // func1(buff, param, value);
    // std::cout << std::get<0>(value) << std::endl;
    // // std::cout << std::get<0>(value) << std::endl;

    // void **fp = func1.target<void *>();
    // auto fp = *func1.target<int (*)(const uint8_t *, const CodecParam &, IntDoubleString &)>();
    // printf("%x\n", fp);
    // printf("%p\n", drivers::codec::codecmanager::GetInstance().GetDecode("UBInt8"));
    // printf("%p\n", drivers::codec::codecmanager::GetInstance().GetEncode("UBInt8"));
    // printf("%p\n", drivers::codec::codecmanager::GetInstance().GetDecode("BitField(0,6)"));
  }

  auto end = std::chrono::system_clock::now();
  auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
  std::cout << double(duration.count()) * std::chrono::microseconds::period::num / std::chrono::microseconds::period::den << std::endl;
  // std::cout << std::get<0>(value) << std::endl;
  // auto func2 = drivers::codec::codecmanager::GetInstance().GetEncode("UBInt8");
}