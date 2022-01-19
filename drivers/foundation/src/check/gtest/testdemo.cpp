#include <iostream>
#include "check.h"
#include <gtest/gtest.h>

TEST(testCase, test1)
{
    std::string func = "crc";
    const uint8_t params[] = {0x01, 0x03, 0x00, 0x01, 0x00, 0x10};
    std::vector<uint8_t> buf;
    auto checkfunc = GetCheckFunc(func);
    checkfunc(params, 6, true, buf);
    EXPECT_EQ(buf[0], 0xC6);
    EXPECT_EQ(buf[1], 0x15);
}
int main(int argc, char **argv)
{
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}