#include <iostream>

#include "codec_manager.h"
int main() {
  drivers::codec::codecmanager::GetInstance().Init();
  auto func1 = drivers::codec::codecmanager::GetInstance().GetDecode("BitField(1,,,5,6)  ");
  if (func1 == nullptr) {
    std::cout << "null!" << std::endl;
    return 0;
  }
  uint8_t buff[8] = {0xFF, 0XFF, 0xFF, 0XFF, 0xFF, 0XFF, 0xFF, 0xaa};
  drivers::codec::CodecParam param;
  param.count = 8;
  param.offset = 7;
  drivers::codec::IntDoubleString value;

  func1(buff, param, value);
  std::cout << std::get<0>(value) << std::endl;
  // auto func2 = drivers::codec::codecmanager::GetInstance().GetEncode("UBInt8");
}