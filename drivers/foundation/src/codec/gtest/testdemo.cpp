#include <gtest/gtest.h>

#include <iostream>

#include "codecmanager.h"

TEST(testCase, test1) {
  uint8_t buff[8] = {0x10, 0x01, 0x01, 0x01};
  CodecParam codeparam;
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("UBInt8");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 0x10);
}
TEST(testCase, test2) {
  uint8_t buff[8];
  CodecParam codeparam;
  std::variant<int64_t, double, std::string> var = (int64_t)0xFF;
  EncodeFunc encodefunc = GetEncode("UBInt8");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0xFF);
}

TEST(testCase, test3) {
  uint8_t buff[8] = {0x01, 0x02, 1, 1};
  CodecParam codeparam;
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("UBInt16");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 0x0102);
}
TEST(testCase, test4) {
  uint8_t buff[8];
  CodecParam codeparam;
  std::variant<int64_t, double, std::string> var = (int64_t)0x0100;
  EncodeFunc encodefunc = GetEncode("UBInt16");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x01);
  EXPECT_EQ((int)buff[1], 0x00);
}

TEST(testCase, test5) {
  uint8_t buff[8] = {0x01, 0x01, 0x01, 1};
  CodecParam codeparam;
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("UBInt24");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 0x010101);
}
TEST(testCase, test6) {
  uint8_t buff[8];
  CodecParam codeparam;
  std::variant<int64_t, double, std::string> var = (int64_t)0x010101;
  EncodeFunc encodefunc = GetEncode("UBInt24");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x01);
  EXPECT_EQ((int)buff[1], 0x01);
  EXPECT_EQ((int)buff[2], 0x01);
}
TEST(testCase, test7) {
  uint8_t buff[8] = {0x01, 0x01, 0x01, 0x01};
  CodecParam codeparam;
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("UBInt32");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 0x01010101);
}
TEST(testCase, test8) {
  uint8_t buff[8];
  CodecParam codeparam;
  std::variant<int64_t, double, std::string> var = (int64_t)0x01010101;
  EncodeFunc encodefunc = GetEncode("UBInt32");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x01);
  EXPECT_EQ((int)buff[1], 0x01);
  EXPECT_EQ((int)buff[2], 0x01);
  EXPECT_EQ((int)buff[3], 0x01);
}
TEST(testCase, test9) {
  uint8_t buff[8] = {0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("UBInt64");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 72340172838076673);
}
TEST(testCase, test10) {
  uint8_t buff[8] = {1, 1, 1, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)72340172838076673;
  EncodeFunc encodefunc = GetEncode("UBInt64");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 1);
  EXPECT_EQ((int)buff[1], 1);
  EXPECT_EQ((int)buff[2], 1);
  EXPECT_EQ((int)buff[3], 1);
  EXPECT_EQ((int)buff[4], 1);
  EXPECT_EQ((int)buff[5], 1);
  EXPECT_EQ((int)buff[6], 1);
  EXPECT_EQ((int)buff[7], 1);
}
TEST(testCase, test11) {
  uint8_t buff[8] = {0x01, 0x01, 0x01, 0x01};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("ULInt8");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 1);
}
TEST(testCase, test12) {
  uint8_t buff[8] = {1, 1, 1, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)1;
  EncodeFunc encodefunc = GetEncode("ULInt8");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 1);
}
TEST(testCase, test13) {
  uint8_t buff[8] = {0x80, 0x01, 0x01, 0x01};
  CodecParam codeparam;
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("ULInt16");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 0x0180);
}
TEST(testCase, test14) {
  uint8_t buff[8];
  CodecParam codeparam;
  std::variant<int64_t, double, std::string> var = (int64_t)(0x0180);
  EncodeFunc encodefunc = GetEncode("ULInt16");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x80);
  EXPECT_EQ((int)buff[1], 0x01);
}
TEST(testCase, test15) {
  uint8_t buff[8] = {0x80, 0x01, 0x01, 0x01};
  CodecParam codeparam;
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("ULInt24");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 0x010180);
}
TEST(testCase, test16) {
  uint8_t buff[8];
  CodecParam codeparam;
  std::variant<int64_t, double, std::string> var = (int64_t)(0x010180);
  EncodeFunc encodefunc = GetEncode("ULInt24");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x80);
  EXPECT_EQ((int)buff[1], 0x01);
  EXPECT_EQ((int)buff[1], 0x01);
}
TEST(testCase, test17) {
  uint8_t buff[8] = {0x80, 0x01, 0x01, 0x01};
  CodecParam codeparam;
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("ULInt32");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 0x01010180);
}
TEST(testCase, test18) {
  uint8_t buff[8];
  CodecParam codeparam;
  std::variant<int64_t, double, std::string> var = (int64_t)0x01010180;
  EncodeFunc encodefunc = GetEncode("ULInt32");

  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x80);
  EXPECT_EQ((int)buff[1], 0x01);
  EXPECT_EQ((int)buff[2], 0x01);
  EXPECT_EQ((int)buff[3], 0x01);
}
TEST(testCase, test19) {
  uint8_t buff[8] = {0x80, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("ULInt64");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 72340172838076800);
}
TEST(testCase, test20) {
  uint8_t buff[8] = {1, 1, 1, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)72340172838076800;
  EncodeFunc encodefunc = GetEncode("ULInt64");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 128);
  EXPECT_EQ((int)buff[1], 1);
  EXPECT_EQ((int)buff[2], 1);
  EXPECT_EQ((int)buff[3], 1);
  EXPECT_EQ((int)buff[4], 1);
  EXPECT_EQ((int)buff[5], 1);
  EXPECT_EQ((int)buff[6], 1);
  EXPECT_EQ((int)buff[7], 1);
}

TEST(testCase, test21) {
  uint8_t buff[8] = {0x88, 1, 1, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("SBInt8");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), -120);
}
TEST(testCase, test22) {
  uint8_t buff[8] = {1, 1, 1, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)-120;
  EncodeFunc encodefunc = GetEncode("SBInt8");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 136);
}
TEST(testCase, test23) {
  uint8_t buff[8] = {0x80, 0x01, 1, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("SBInt16");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), -0x7FFF);
}
TEST(testCase, test24) {
  uint8_t buff[8] = {1, 1, 1, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)-30719;
  EncodeFunc encodefunc = GetEncode("SBInt16");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 136);
  EXPECT_EQ((int)buff[1], 1);
}
TEST(testCase, test25) {
  uint8_t buff[8] = {0x80, 0x01, 0x01, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("SBInt24");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), -8388351);
}
TEST(testCase, test26) {
  uint8_t buff[8] = {1, 1, 1, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)-8388351;
  EncodeFunc encodefunc = GetEncode("SBInt24");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 128);
  EXPECT_EQ((int)buff[1], 1);
  EXPECT_EQ((int)buff[2], 1);
}
TEST(testCase, test27) {
  uint8_t buff[8] = {0x80, 0x00, 0x00, 0x01};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("SBInt32");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), -2147483647);
}
TEST(testCase, test28) {
  uint8_t buff[8] = {1, 1, 1, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)-2147483647;
  EncodeFunc encodefunc = GetEncode("SBInt32");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 128);
  EXPECT_EQ((int)buff[1], 0);
  EXPECT_EQ((int)buff[2], 0);
  EXPECT_EQ((int)buff[3], 1);
}
TEST(testCase, test29) {
  uint8_t buff[8] = {0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("SBInt64");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), -9223372036854775807);
}
TEST(testCase, test30) {
  uint8_t buff[8] = {1, 1, 1, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var =
      (int64_t)-9223372036854775807;
  EncodeFunc encodefunc = GetEncode("SBInt64");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 128);
  EXPECT_EQ((int)buff[1], 0);
  EXPECT_EQ((int)buff[2], 0);
  EXPECT_EQ((int)buff[3], 0);
  EXPECT_EQ((int)buff[4], 0);
  EXPECT_EQ((int)buff[5], 0);
  EXPECT_EQ((int)buff[6], 0);
  EXPECT_EQ((int)buff[7], 1);
}
TEST(testCase, test31) {
  uint8_t buff[8] = {0x88, 1, 1, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("SLInt8");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), -120);
}
TEST(testCase, test32) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)-120;
  EncodeFunc encodefunc = GetEncode("SLInt8");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 136);
}
TEST(testCase, test33) {
  uint8_t buff[8] = {0x01, 0x88, 1, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("SLInt16");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), -30719);
}
TEST(testCase, test34) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)-30719;
  EncodeFunc encodefunc = GetEncode("SLInt16");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 1);
  EXPECT_EQ((int)buff[1], 136);
}
TEST(testCase, test35) {
  uint8_t buff[8] = {0x01, 0x01, 0x80, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("SLInt24");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), -8388351);
}
TEST(testCase, test36) {
  uint8_t buff[8] = {1, 1, 1, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)-8388351;
  EncodeFunc encodefunc = GetEncode("SLInt24");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 1);
  EXPECT_EQ((int)buff[1], 1);
  EXPECT_EQ((int)buff[2], 128);
}
TEST(testCase, test37) {
  uint8_t buff[8] = {0x01, 0x00, 0x00, 0x80};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("SLInt32");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), -2147483647);
}
TEST(testCase, test38) {
  uint8_t buff[8] = {1, 1, 1, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)-2147483647;
  EncodeFunc encodefunc = GetEncode("SLInt32");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 1);
  EXPECT_EQ((int)buff[1], 0);
  EXPECT_EQ((int)buff[2], 0);
  EXPECT_EQ((int)buff[3], 128);
}
TEST(testCase, test39) {
  uint8_t buff[8] = {0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("SLInt64");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), -9223372036854775807);
}
TEST(testCase, test40) {
  uint8_t buff[8] = {1, 1, 1, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var =
      (int64_t)-9223372036854775807;
  EncodeFunc encodefunc = GetEncode("SLInt64");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 1);
  EXPECT_EQ((int)buff[1], 0);
  EXPECT_EQ((int)buff[2], 0);
  EXPECT_EQ((int)buff[3], 0);
  EXPECT_EQ((int)buff[4], 0);
  EXPECT_EQ((int)buff[5], 0);
  EXPECT_EQ((int)buff[6], 0);
  EXPECT_EQ((int)buff[7], 128);
}
TEST(testCase, test41) {
  uint8_t buff[8] = {0xC1, 0x48, 0x00, 0x00};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("BFloat32");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<1>(var), -12.5);
}
TEST(testCase, test42) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (double)(-12.5);
  EncodeFunc encodefunc = GetEncode("BFloat32");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 193);
  EXPECT_EQ((int)buff[1], 72);
  EXPECT_EQ((int)buff[2], 0);
  EXPECT_EQ((int)buff[3], 0);
}
TEST(testCase, test43) {
  uint8_t buff[8] = {0xC1, 0x48, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("BFloat64");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<1>(var), -3145728);
}

TEST(testCase, test44) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (double)(-3145728);
  EncodeFunc encodefunc = GetEncode("BFloat64");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 193);
  EXPECT_EQ((int)buff[1], 72);
  EXPECT_EQ((int)buff[2], 0);
  EXPECT_EQ((int)buff[3], 0);
  EXPECT_EQ((int)buff[4], 0);
  EXPECT_EQ((int)buff[5], 0);
  EXPECT_EQ((int)buff[6], 0);
  EXPECT_EQ((int)buff[7], 0);
}
TEST(testCase, test45) {
  uint8_t buff[8] = {0x00, 0x00, 0x48, 0xC1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("LFloat32");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<1>(var), -12.5);
}
TEST(testCase, test46) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (double)(-12.5);
  EncodeFunc encodefunc = GetEncode("LFloat32");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x00);
  EXPECT_EQ((int)buff[1], 0x00);
  EXPECT_EQ((int)buff[2], 0x48);
  EXPECT_EQ((int)buff[3], 0xc1);
}
TEST(testCase, test47) {
  uint8_t buff[8] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x48, 0xC1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("LFloat64");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<1>(var), -3145728);
}

TEST(testCase, test48) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (double)(-3145728);
  EncodeFunc encodefunc = GetEncode("LFloat64");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x00);
  EXPECT_EQ((int)buff[1], 0x00);
  EXPECT_EQ((int)buff[2], 0x00);
  EXPECT_EQ((int)buff[3], 0x00);
  EXPECT_EQ((int)buff[4], 0x00);
  EXPECT_EQ((int)buff[5], 0x00);
  EXPECT_EQ((int)buff[6], 0x48);
  EXPECT_EQ((int)buff[7], 0xC1);
}
TEST(testCase, test49) {
  uint8_t buff[8] = {0xFF, 0x01, 1, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("SHBInt16");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), -32513);
}
TEST(testCase, test50) {
  uint8_t buff[8] = {0x01, 0xFF, 1, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("SHLInt16");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), -32513);
}
TEST(testCase, test51) {
  uint8_t buff[8] = {0x31, 0x30, 0x33, 0x39};
  CodecParam codeparam = {0, 4, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("BB30");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 0x1039);
}
TEST(testCase, test52) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 2, 0, 0};
  std::variant<int64_t, double, std::string> var = (std::string)("1039");
  EncodeFunc encodefunc = GetEncode("BB30");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x31);
  EXPECT_EQ((int)buff[1], 0x30);
  EXPECT_EQ((int)buff[2], 0x33);
  EXPECT_EQ((int)buff[3], 0x39);
}
TEST(testCase, test53) {
  uint8_t buff[8] = {'C', '1', '4', '8', '0', '0', '0', '0'};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("HEXSTRBFloat32");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<1>(var), -12.5);
}
TEST(testCase, test54) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (double)(-12.5);
  EncodeFunc encodefunc = GetEncode("HEXSTRBFloat32");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 'C');
  EXPECT_EQ((int)buff[1], '1');
  EXPECT_EQ((int)buff[2], '4');
  EXPECT_EQ((int)buff[3], '8');
  EXPECT_EQ((int)buff[4], '0');
  EXPECT_EQ((int)buff[5], '0');
  EXPECT_EQ((int)buff[6], '0');
  EXPECT_EQ((int)buff[7], '0');
}
TEST(testCase, test55) {
  uint8_t buff[8] = {'0', '0', '0', '0', '4', '8', 'C', '1'};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("HEXSTRLFloat32");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<1>(var), -12.5);
}
TEST(testCase, test56) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (double)(-12.5);
  EncodeFunc encodefunc = GetEncode("HEXSTRLFloat32");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], '0');
  EXPECT_EQ((int)buff[1], '0');
  EXPECT_EQ((int)buff[2], '0');
  EXPECT_EQ((int)buff[3], '0');
  EXPECT_EQ((int)buff[4], '4');
  EXPECT_EQ((int)buff[5], '8');
  EXPECT_EQ((int)buff[6], 'C');
  EXPECT_EQ((int)buff[7], '1');
}
TEST(testCase, test57) {
  uint8_t buff[16] = {'C', '1', '4', '8', '0', '0', '0', '0',
                      '0', '0', '0', '0', '0', '0', '0', '0'};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("HEXSTRBFloat64");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<1>(var), -3145728);
}
TEST(testCase, test58) {
  uint8_t buff[16];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (double)(-3145728);
  EncodeFunc encodefunc = GetEncode("HEXSTRBFloat64");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 'C');
  EXPECT_EQ((int)buff[1], '1');
  EXPECT_EQ((int)buff[2], '4');
  EXPECT_EQ((int)buff[3], '8');
  EXPECT_EQ((int)buff[4], '0');
  EXPECT_EQ((int)buff[5], '0');
  EXPECT_EQ((int)buff[6], '0');
  EXPECT_EQ((int)buff[7], '0');
  EXPECT_EQ((int)buff[8], '0');
  EXPECT_EQ((int)buff[9], '0');
  EXPECT_EQ((int)buff[10], '0');
  EXPECT_EQ((int)buff[11], '0');
  EXPECT_EQ((int)buff[12], '0');
  EXPECT_EQ((int)buff[13], '0');
  EXPECT_EQ((int)buff[14], '0');
  EXPECT_EQ((int)buff[15], '0');
}
TEST(testCase, test59) {
  uint8_t buff[16] = {'0', '0', '0', '0', '0', '0', '0', '0',
                      '0', '0', '0', '0', '4', '8', 'C', '1'};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("HEXSTRLFloat64");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<1>(var), -3145728);
}
TEST(testCase, test60) {
  uint8_t buff[16];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (double)(-3145728);
  EncodeFunc encodefunc = GetEncode("HEXSTRLFloat64");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], '0');
  EXPECT_EQ((int)buff[1], '0');
  EXPECT_EQ((int)buff[2], '0');
  EXPECT_EQ((int)buff[3], '0');
  EXPECT_EQ((int)buff[4], '0');
  EXPECT_EQ((int)buff[5], '0');
  EXPECT_EQ((int)buff[6], '0');
  EXPECT_EQ((int)buff[7], '0');
  EXPECT_EQ((int)buff[8], '0');
  EXPECT_EQ((int)buff[9], '0');
  EXPECT_EQ((int)buff[10], '0');
  EXPECT_EQ((int)buff[11], '0');
  EXPECT_EQ((int)buff[12], '4');
  EXPECT_EQ((int)buff[13], '8');
  EXPECT_EQ((int)buff[14], 'C');
  EXPECT_EQ((int)buff[15], '1');
}
TEST(testCase, test61) {
  uint8_t buff[8] = {0x12, 0x34, 0x56, 0x78};
  CodecParam codeparam = {0, 3, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("HB");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<2>(var), "123456");
}
TEST(testCase, test62) {
  uint8_t buff[8] = {0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x31, 0x32};
  CodecParam codeparam = {0, 8, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("BH");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 0xABCDEF12);
}
TEST(testCase, test63) {
  uint8_t buff[8] = {0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x31, 0x32};
  CodecParam codeparam = {0, 8, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("AsciiString");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<2>(var), "ABCDEF12");
}
TEST(testCase, test64) {
  uint8_t buff[8] = {0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x31, 0x32};
  CodecParam codeparam = {0, 8, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("B30UBInt");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 0xABCDEF12);
}
TEST(testCase, test65) {
  uint8_t buff[8] = {0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x31, 0x32};
  CodecParam codeparam = {0, 8, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("B30ULInt");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 0x12EFCDAB);
}
TEST(testCase, test66) {
  uint8_t buff[8] = {0x38, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x31};
  CodecParam codeparam = {0, 8, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("B30SBInt");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), -2147483647);
}
TEST(testCase, test67) {
  uint8_t buff[8] = {0x30, 0x31, 0x30, 0x30, 0x30, 0x30, 0x38, 0x30};
  CodecParam codeparam = {0, 8, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("B30SLInt");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), -2147483647);
}
TEST(testCase, test68) {
  uint8_t buff[8] = {0x41, 0x32};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("B30UBInt8");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 0xA2);
}
TEST(testCase, test69) {
  uint8_t buff[8] = {0x31, 0x32, 0x33, 0x34};
  CodecParam codeparam = {5, 3, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("HexString");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<2>(var), "3132330");
}
TEST(testCase, test70) {
  uint8_t buff[8] = {0x01, 0x02, 0x03, 0x04};
  CodecParam codeparam = {0, 4, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("B30B");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 0x3031303230333034);
}
TEST(testCase, test71) {
  uint8_t buff[8] = {0x39, 0x3A, 0x3B, 0x3c, 0x31, 0x30};
  CodecParam codeparam = {0, 6, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("HEXB30");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<2>(var), "9ABC10");
}
TEST(testCase, test72) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(-1);
  EncodeFunc encodefunc = GetEncode("SHBInt8");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x81);
}
TEST(testCase, test73) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(-257);
  EncodeFunc encodefunc = GetEncode("SHBInt16");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x81);
  EXPECT_EQ((int)buff[1], 0x01);
}
TEST(testCase, test74) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(-16777217);
  EncodeFunc encodefunc = GetEncode("SHBInt32");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x81);
  EXPECT_EQ((int)buff[1], 0x00);
  EXPECT_EQ((int)buff[2], 0x00);
  EXPECT_EQ((int)buff[3], 0x01);
}
TEST(testCase, test75) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var =
      (int64_t)(-72057594037927937);
  EncodeFunc encodefunc = GetEncode("SHBInt64");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x81);
  EXPECT_EQ((int)buff[1], 0x00);
  EXPECT_EQ((int)buff[2], 0x00);
  EXPECT_EQ((int)buff[3], 0x00);
  EXPECT_EQ((int)buff[4], 0x00);
  EXPECT_EQ((int)buff[5], 0x00);
  EXPECT_EQ((int)buff[6], 0x00);
  EXPECT_EQ((int)buff[7], 0x01);
}
TEST(testCase, test76) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(-1);
  EncodeFunc encodefunc = GetEncode("SHLInt8");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x81);
}
TEST(testCase, test77) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(-257);
  EncodeFunc encodefunc = GetEncode("SHLInt16");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x01);
  EXPECT_EQ((int)buff[1], 0x81);
}
TEST(testCase, test78) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(-16777217);
  EncodeFunc encodefunc = GetEncode("SHLInt32");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x01);
  EXPECT_EQ((int)buff[1], 0x00);
  EXPECT_EQ((int)buff[2], 0x00);
  EXPECT_EQ((int)buff[3], 0x81);
}
TEST(testCase, test79) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var =
      (int64_t)(-72057594037927937);
  EncodeFunc encodefunc = GetEncode("SHLInt64");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x01);
  EXPECT_EQ((int)buff[1], 0x00);
  EXPECT_EQ((int)buff[2], 0x00);
  EXPECT_EQ((int)buff[3], 0x00);
  EXPECT_EQ((int)buff[4], 0x00);
  EXPECT_EQ((int)buff[5], 0x00);
  EXPECT_EQ((int)buff[6], 0x00);
  EXPECT_EQ((int)buff[7], 0x81);
}
TEST(testCase, test80) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(128);
  EncodeFunc encodefunc = GetEncode("HUBInt8");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x38);
  EXPECT_EQ((int)buff[1], 0x30);
}
TEST(testCase, test81) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(32896);
  EncodeFunc encodefunc = GetEncode("HUBInt16");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x38);
  EXPECT_EQ((int)buff[1], 0x30);
  EXPECT_EQ((int)buff[2], 0x38);
  EXPECT_EQ((int)buff[3], 0x30);
}
TEST(testCase, test82) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(2155905152);
  EncodeFunc encodefunc = GetEncode("HUBInt32");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x38);
  EXPECT_EQ((int)buff[1], 0x30);
  EXPECT_EQ((int)buff[2], 0x38);
  EXPECT_EQ((int)buff[3], 0x30);
  EXPECT_EQ((int)buff[4], 0x38);
  EXPECT_EQ((int)buff[5], 0x30);
  EXPECT_EQ((int)buff[6], 0x38);
  EXPECT_EQ((int)buff[7], 0x30);
}
TEST(testCase, test83) {
  uint8_t buff[16];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var =
      (int64_t)(1157442765409226768);
  EncodeFunc encodefunc = GetEncode("HUBInt64");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x31);
  EXPECT_EQ((int)buff[1], 0x30);
  EXPECT_EQ((int)buff[2], 0x31);
  EXPECT_EQ((int)buff[3], 0x30);
  EXPECT_EQ((int)buff[4], 0x31);
  EXPECT_EQ((int)buff[5], 0x30);
  EXPECT_EQ((int)buff[6], 0x31);
  EXPECT_EQ((int)buff[7], 0x30);
  EXPECT_EQ((int)buff[8], 0x31);
  EXPECT_EQ((int)buff[9], 0x30);
  EXPECT_EQ((int)buff[10], 0x31);
  EXPECT_EQ((int)buff[11], 0x30);
  EXPECT_EQ((int)buff[12], 0x31);
  EXPECT_EQ((int)buff[13], 0x30);
  EXPECT_EQ((int)buff[14], 0x31);
  EXPECT_EQ((int)buff[15], 0x30);
}
TEST(testCase, test84) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(128);
  EncodeFunc encodefunc = GetEncode("HULInt8");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x30);
  EXPECT_EQ((int)buff[1], 0x38);
}
TEST(testCase, test85) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(32896);
  EncodeFunc encodefunc = GetEncode("HULInt16");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x30);
  EXPECT_EQ((int)buff[1], 0x38);
  EXPECT_EQ((int)buff[2], 0x30);
  EXPECT_EQ((int)buff[3], 0x38);
}
TEST(testCase, test86) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(2155905152);
  EncodeFunc encodefunc = GetEncode("HULInt32");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x30);
  EXPECT_EQ((int)buff[1], 0x38);
  EXPECT_EQ((int)buff[2], 0x30);
  EXPECT_EQ((int)buff[3], 0x38);
  EXPECT_EQ((int)buff[4], 0x30);
  EXPECT_EQ((int)buff[5], 0x38);
  EXPECT_EQ((int)buff[6], 0x30);
  EXPECT_EQ((int)buff[7], 0x38);
}
TEST(testCase, test87) {
  uint8_t buff[16];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var =
      (int64_t)(1157442765409226768);
  EncodeFunc encodefunc = GetEncode("HULInt64");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x30);
  EXPECT_EQ((int)buff[1], 0x31);
  EXPECT_EQ((int)buff[2], 0x30);
  EXPECT_EQ((int)buff[3], 0x31);
  EXPECT_EQ((int)buff[4], 0x30);
  EXPECT_EQ((int)buff[5], 0x31);
  EXPECT_EQ((int)buff[6], 0x30);
  EXPECT_EQ((int)buff[7], 0x31);
  EXPECT_EQ((int)buff[8], 0x30);
  EXPECT_EQ((int)buff[9], 0x31);
  EXPECT_EQ((int)buff[10], 0x30);
  EXPECT_EQ((int)buff[11], 0x31);
  EXPECT_EQ((int)buff[12], 0x30);
  EXPECT_EQ((int)buff[13], 0x31);
  EXPECT_EQ((int)buff[14], 0x30);
  EXPECT_EQ((int)buff[15], 0x31);
}
TEST(testCase, test88) {
  uint8_t buff[8] = {1, 1, 1, 1};
  CodecParam codeparam = {0, 6, 0, 0};
  std::variant<int64_t, double, std::string> var =
      (std::string)("313236343839");
  EncodeFunc encodefunc = GetEncode("HB");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x31);
  EXPECT_EQ((int)buff[1], 0x32);
  EXPECT_EQ((int)buff[2], 0x36);
  EXPECT_EQ((int)buff[3], 0x34);
  EXPECT_EQ((int)buff[4], 0x38);
  EXPECT_EQ((int)buff[5], 0x39);
}
TEST(testCase, test89) {
  uint8_t buff[8] = {1, 1, 1, 1};
  CodecParam codeparam = {0, 2, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(0x3132);
  EncodeFunc encodefunc = GetEncode("BH");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], '3');
  EXPECT_EQ((int)buff[1], '1');
  EXPECT_EQ((int)buff[2], '3');
  EXPECT_EQ((int)buff[3], '2');
}
TEST(testCase, test90) {
  uint8_t buff[8] = {0x87, 0x92, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("XTDFloat32");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<1>(var), -73);
}
TEST(testCase, test91) {
  uint8_t buff[8] = {0x77, 0x92, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
  CodecParam codeparam = {0, 1, 6, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("Bit");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 1);
}
TEST(testCase, test92) {
  uint8_t buff[8] = {1, 1, 1, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(513);
  EncodeFunc encodefunc = GetEncode("Low16H");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 1);
  EXPECT_EQ((int)buff[1], 2);
}
TEST(testCase, test93) {
  uint8_t buff[8] = {0x01, 0x02, 0x01, 0x01};
  CodecParam codeparam;
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("Low16H");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 0x0201);
}
TEST(testCase, test94) {
  uint8_t buff[8] = {1, 1, 1, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(50594050);
  EncodeFunc encodefunc = GetEncode("L2");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 1);
  EXPECT_EQ((int)buff[1], 2);
  EXPECT_EQ((int)buff[2], 3);
  EXPECT_EQ((int)buff[3], 4);
}
TEST(testCase, test95) {
  uint8_t buff[8] = {0x01, 0x02, 0x03, 0x04};
  CodecParam codeparam;
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("L2");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 0x03040102);
}
TEST(testCase, test96) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(-32511);
  EncodeFunc encodefunc = GetEncode("L2SInt16");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x01);
  EXPECT_EQ((int)buff[1], 0x81);
}
TEST(testCase, test97) {
  uint8_t buff[8] = {0x01, 0x80, 0x01, 0x01};
  CodecParam codeparam;
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("L2SInt16");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), -0x7FFF);
}
TEST(testCase, test98) {
  uint8_t buff[8] = {1, 1, 1, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(-16);
  EncodeFunc encodefunc = GetEncode("L2SInt32");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0xff);
  EXPECT_EQ((int)buff[1], 0xf0);
  EXPECT_EQ((int)buff[2], 0xff);
  EXPECT_EQ((int)buff[3], 0xff);
}
TEST(testCase, test99) {
  uint8_t buff[8] = {0xFF, 0xF0, 0xFF, 0xFF};
  CodecParam codeparam;
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("L2SInt32");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), -0x10);
}

TEST(testCase, test100) {
  uint8_t buff[8] = {0x00, 0x00, 0xc1, 0x48};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("L2Float");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<1>(var), -12.5);
}

TEST(testCase, test101) {
  uint8_t buff[8] = {'8', '8', '8', '8', '2', '0', '1', '0'};
  CodecParam codeparam = {0, 8, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("HEXSTRUBInt");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 0x88882010);
}

TEST(testCase, test102) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 4, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(0xFEDCBA98);
  EncodeFunc encodefunc = GetEncode("HEXSTRUBInt");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 'F');
  EXPECT_EQ((int)buff[1], 'E');
  EXPECT_EQ((int)buff[2], 'D');
  EXPECT_EQ((int)buff[3], 'C');
  EXPECT_EQ((int)buff[4], 'B');
  EXPECT_EQ((int)buff[5], 'A');
  EXPECT_EQ((int)buff[6], '9');
  EXPECT_EQ((int)buff[7], '8');
}

TEST(testCase, test103) {
  uint8_t buff[8] = {'1', '0', '2', '0', '8', '8', '8', '8'};
  CodecParam codeparam = {0, 8, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("HEXSTRULInt");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 0x88882010);
}

TEST(testCase, test104) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 4, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(0xFEDCBA98);
  EncodeFunc encodefunc = GetEncode("HEXSTRULInt");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], '9');
  EXPECT_EQ((int)buff[1], '8');
  EXPECT_EQ((int)buff[2], 'B');
  EXPECT_EQ((int)buff[3], 'A');
  EXPECT_EQ((int)buff[4], 'D');
  EXPECT_EQ((int)buff[5], 'C');
  EXPECT_EQ((int)buff[6], 'F');
  EXPECT_EQ((int)buff[7], 'E');
}

TEST(testCase, test105) {
  uint8_t buff[8] = {'8', '8', '8', '8', '2', '0', '1', '0'};
  CodecParam codeparam = {0, 8, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("HEXSTRSBInt");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), -0x7777DFF0);
}

TEST(testCase, test106) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 4, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(-0x7777DFF0);
  EncodeFunc encodefunc = GetEncode("HEXSTRSBInt");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], '8');
  EXPECT_EQ((int)buff[1], '8');
  EXPECT_EQ((int)buff[2], '8');
  EXPECT_EQ((int)buff[3], '8');
  EXPECT_EQ((int)buff[4], '2');
  EXPECT_EQ((int)buff[5], '0');
  EXPECT_EQ((int)buff[6], '1');
  EXPECT_EQ((int)buff[7], '0');
}

TEST(testCase, test107) {
  uint8_t buff[8] = {'1', '0', '2', '0', '8', '8', '8', '8'};
  CodecParam codeparam = {0, 8, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("HEXSTRSLInt");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), -0x7777DFF0);
}

TEST(testCase, test108) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 4, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(-0x7777DFF0);
  EncodeFunc encodefunc = GetEncode("HEXSTRSLInt");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], '1');
  EXPECT_EQ((int)buff[1], '0');
  EXPECT_EQ((int)buff[2], '2');
  EXPECT_EQ((int)buff[3], '0');
  EXPECT_EQ((int)buff[4], '8');
  EXPECT_EQ((int)buff[5], '8');
  EXPECT_EQ((int)buff[6], '8');
  EXPECT_EQ((int)buff[7], '8');
}

TEST(testCase, test109) {
  uint8_t buff[8] = {0x39, 0x32, '2', '0', '8', '8', '8', '8'};
  CodecParam codeparam = {0, 2, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("HexDirect");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<2>(var), "3932");
}
TEST(testCase, test110) {
  uint8_t buff[8] = {0xC8, 0x80, 0x00, '0', '8', '8', '8', '8'};
  CodecParam codeparam = {0, 3, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("JKQFloat30");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<1>(var), -20);
}
TEST(testCase, test111) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(-120);
  EncodeFunc encodefunc = GetEncode("HSBInt8");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], '8');
  EXPECT_EQ((int)buff[1], '8');
}
TEST(testCase, test112) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(-30719);
  EncodeFunc encodefunc = GetEncode("HSBInt16");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], '8');
  EXPECT_EQ((int)buff[1], '8');
  EXPECT_EQ((int)buff[2], '0');
  EXPECT_EQ((int)buff[3], '1');
}
TEST(testCase, test113) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(-2147483647);
  EncodeFunc encodefunc = GetEncode("HSBInt32");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], '8');
  EXPECT_EQ((int)buff[1], '0');
  EXPECT_EQ((int)buff[2], '0');
  EXPECT_EQ((int)buff[3], '0');
  EXPECT_EQ((int)buff[4], '0');
  EXPECT_EQ((int)buff[5], '0');
  EXPECT_EQ((int)buff[6], '0');
  EXPECT_EQ((int)buff[7], '1');
}
TEST(testCase, test114) {
  uint8_t buff[16];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var =
      (int64_t)(-9223372036854775807);
  EncodeFunc encodefunc = GetEncode("HSBInt64");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], '8');
  EXPECT_EQ((int)buff[1], '0');
  EXPECT_EQ((int)buff[2], '0');
  EXPECT_EQ((int)buff[3], '0');
  EXPECT_EQ((int)buff[4], '0');
  EXPECT_EQ((int)buff[5], '0');
  EXPECT_EQ((int)buff[6], '0');
  EXPECT_EQ((int)buff[7], '0');
  EXPECT_EQ((int)buff[8], '0');
  EXPECT_EQ((int)buff[9], '0');
  EXPECT_EQ((int)buff[10], '0');
  EXPECT_EQ((int)buff[11], '0');
  EXPECT_EQ((int)buff[12], '0');
  EXPECT_EQ((int)buff[13], '0');
  EXPECT_EQ((int)buff[14], '0');
  EXPECT_EQ((int)buff[15], '1');
}
TEST(testCase, test115) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(-120);
  EncodeFunc encodefunc = GetEncode("HSLInt8");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], '8');
  EXPECT_EQ((int)buff[1], '8');
}
TEST(testCase, test116) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(-30719);
  EncodeFunc encodefunc = GetEncode("HSLInt16");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], '0');
  EXPECT_EQ((int)buff[1], '1');
  EXPECT_EQ((int)buff[2], '8');
  EXPECT_EQ((int)buff[3], '8');
}
TEST(testCase, test117) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(-2147483647);
  EncodeFunc encodefunc = GetEncode("HSLInt32");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], '0');
  EXPECT_EQ((int)buff[1], '1');
  EXPECT_EQ((int)buff[2], '0');
  EXPECT_EQ((int)buff[3], '0');
  EXPECT_EQ((int)buff[4], '0');
  EXPECT_EQ((int)buff[5], '0');
  EXPECT_EQ((int)buff[6], '8');
  EXPECT_EQ((int)buff[7], '0');
}
TEST(testCase, test118) {
  uint8_t buff[16];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var =
      (int64_t)(-9223372036854775807);
  EncodeFunc encodefunc = GetEncode("HSLInt64");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], '0');
  EXPECT_EQ((int)buff[1], '1');
  EXPECT_EQ((int)buff[2], '0');
  EXPECT_EQ((int)buff[3], '0');
  EXPECT_EQ((int)buff[4], '0');
  EXPECT_EQ((int)buff[5], '0');
  EXPECT_EQ((int)buff[6], '0');
  EXPECT_EQ((int)buff[7], '0');
  EXPECT_EQ((int)buff[8], '0');
  EXPECT_EQ((int)buff[9], '0');
  EXPECT_EQ((int)buff[10], '0');
  EXPECT_EQ((int)buff[11], '0');
  EXPECT_EQ((int)buff[12], '0');
  EXPECT_EQ((int)buff[13], '0');
  EXPECT_EQ((int)buff[14], '8');
  EXPECT_EQ((int)buff[15], '0');
}

TEST(testCase, test119) {
  uint8_t buff[8] = {0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00};
  CodecParam codeparam = {0, 8, 0, 0, "0-62"};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("BitField");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 0x7F00FF00FF00FF00);
}

TEST(testCase, test120) {
  uint8_t buff[8] = {0x31, 0x20, 0x32, 0x20, 0x33, 0x20, 0x34};
  CodecParam codeparam = {0, 8, 0, 0, "1,4,6"};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("SantakStr");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<2>(var), "16263");
}
TEST(testCase, test121) {
  uint8_t buff[8] = {0x31, 0x32, '.', 0x33, 0x34};
  CodecParam codeparam = {0, 5, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("FloatStr");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<1>(var), 12.34);
}
TEST(testCase, test122) {
  uint8_t buff[8] = {'-', 0x31, 0x32, 0x33, 0x34};
  CodecParam codeparam = {0, 5, 0, 0};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("FloatStr");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<1>(var), -1234);
}

TEST(testCase, test123) {
  uint8_t buff[8] = {0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00};
  CodecParam codeparam = {0, 8, 0, 0, "7"};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("BytesOneInt");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 1);
}

TEST(testCase, test124) {
  uint8_t buff[8] = {0x31, 0x41, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00};
  CodecParam codeparam = {0, 2, 0, 0, "0-4"};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("HexStrBitStruct");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 0x1A);
}

TEST(testCase, test125) {
  uint8_t buff[8] = {0x01, 0x01};
  CodecParam codeparam = {0, 2, 0, 0, "257,B"};
  std::variant<int64_t, double, std::string> var;
  DecodeFunc decodefunc = GetDecode("IsEqual");
  decodefunc(buff, codeparam, var);
  EXPECT_EQ(std::get<0>(var), 1);
}
TEST(testCase, test127) {
  uint8_t buff[8] = {1, 1, 1, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)-120;
  EncodeFunc encodefunc = GetEncode("SBBit8");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 136);
}
TEST(testCase, test128) {
  uint8_t buff[8] = {1, 1, 1, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)-30719;
  EncodeFunc encodefunc = GetEncode("SBBit16");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 136);
  EXPECT_EQ((int)buff[1], 1);
}
TEST(testCase, test129) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)-120;
  EncodeFunc encodefunc = GetEncode("SLBit8");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 136);
}
TEST(testCase, test130) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)-30719;
  EncodeFunc encodefunc = GetEncode("SLBit16");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 1);
  EXPECT_EQ((int)buff[1], 136);
}
TEST(testCase, test131) {
  uint8_t buff[8] = {1, 1, 1, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)-120;
  EncodeFunc encodefunc = GetEncode("SBBitField8");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 136);
}
TEST(testCase, test132) {
  uint8_t buff[8] = {1, 1, 1, 1};
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)-30719;
  EncodeFunc encodefunc = GetEncode("SBBitField16");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 136);
  EXPECT_EQ((int)buff[1], 1);
}
TEST(testCase, test133) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)-120;
  EncodeFunc encodefunc = GetEncode("SLBitField8");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 136);
}
TEST(testCase, test134) {
  uint8_t buff[8];
  CodecParam codeparam = {0, 0, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)-30719;
  EncodeFunc encodefunc = GetEncode("SLBitField16");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 1);
  EXPECT_EQ((int)buff[1], 136);
}
TEST(testCase, test135) {
  uint8_t buff[16];
  CodecParam codeparam = {0, 2, 0, 0};
  std::variant<int64_t, double, std::string> var = (std::string)("80");
  EncodeFunc encodefunc = GetEncode("AsciiToHex");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x80);
}

TEST(testCase, test136) {
  uint8_t buff[16];
  CodecParam codeparam = {0, 2, 0, 0};
  std::variant<int64_t, double, std::string> var = (int64_t)(0);
  EncodeFunc encodefunc = GetEncode("LecsLen");
  encodefunc(var, codeparam, buff);
  EXPECT_EQ((int)buff[0], 0x30);
  EXPECT_EQ((int)buff[1], 0x30);
  EXPECT_EQ((int)buff[2], 0x30);
  EXPECT_EQ((int)buff[3], 0x30);
}

int main(int argc, char **argv) {
  testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
