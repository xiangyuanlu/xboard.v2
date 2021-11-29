#include <gtest/gtest.h>
#include "transfer/utils.h"

using namespace xbrother::transfer;

TEST(Transfer, SplitParams) {
  auto ret = SplitParams("transfer=ComTransfer;com=/dev/ttys2;baudrate=9600;parity=None;databits=1;timeout=1000;addr=01");
  for (auto &item : ret) {
    printf("%s===%s\r\n", item.first.c_str(), item.second.c_str());
  }
  EXPECT_EQ(ret.size(), 7);
  EXPECT_EQ(ret["transfer"], "ComTransfer");
  EXPECT_EQ(ret["parity"], "None");
  EXPECT_EQ(ret["addr"], "01");
}

/*
int main(int argc, char* argv[]) {
    testing::InitGoogleTest(&argc, argv);

    return RUN_ALL_TESTS();
}
 */
