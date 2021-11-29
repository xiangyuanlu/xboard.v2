//
// Created by chenjiachuan on 2019/7/17.
//

#include "gtest/gtest.h"
#include <string>
#include <glog/logging.h>
#include "Encrypt.h"
#include "EncryptPrivate.h"

using namespace std;

TEST(Decrypt,decrypt_test){
    ENCRYPT_RSLT_STRU param;
    DECRYPT_RSLT_STRU result;
    DeCrypt(&param,&result);
}

int main(int argc, char **argv){
    google::InitGoogleLogging(argv[0]);
    ::testing::InitGoogleTest(&argc,argv);
    return  RUN_ALL_TESTS();
}
