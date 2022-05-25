#include "testClass.h"

#include <iostream>
#include <thread>
using namespace std;

namespace xbrother {
namespace xboard {
testClass::testClass(/* args */) {}

testClass::~testClass() {}

void testClass::Init(ISouthPlatform *pl, string pluginPath) {
  pl_ = pl;
  pluginPath_ = pluginPath;
  thread th1(&testClass::testRun1, this);
  th1.detach();
  thread th2(&testClass::testRun2, this);
  th2.detach();
}

void testClass::testRun1() {
  IBlobPusher *pusher = nullptr;
  cout << "testRun1 start" << endl;
  while (pusher == nullptr) {
    pusher = pl_->BlobPusherCreate();
    this_thread::sleep_for(1000ms);
  }
  cout << "BlobPusherCreate success" << endl;
  int i = 1;
  while (i < 5) {
    BlobInfo info;
    info.Key = "0_1_" + to_string(i++);
    info.Mime = "Mime0";

    int count = 0;
    if (pusher->Open(info) == 0) {
      char mem[1024 * 100];
      size_t nread;
      char *ptr;
      string fileName = pluginPath_ + "/libmodbus_driver.so";
      FILE *local = fopen(fileName.c_str(), "rb");
      if (!local) {
        cout << "open file " << fileName << " error" << endl;
        continue;
      }
      int rc = 0;
      do {
        nread = fread(mem, 1, sizeof(mem), local);
        if (nread <= 0) {
          break;
        }
        pusher->Write(mem, nread);
        count += nread;
      } while (true);

      pusher->Close();
      fclose(local);
    }
    cout << "write file count:" << count << endl;
    this_thread::sleep_for(10000ms);
  }
  pl_->BlobPusherDestory(pusher);
  cout << "testRun end" << endl;
}

void testClass::testRun2() {
  IBlobPusher *pusher = nullptr;
  cout << "testRun2 start" << endl;
  while (pusher == nullptr) {
    pusher = pl_->BlobPusherCreate();
    this_thread::sleep_for(1000ms);
  }
  cout << "BlobPusherCreate success" << endl;
  int i = 1;
  while (i < 5) {
    BlobInfo info;
    info.Key = "0_2_" + to_string(i++);
    info.Mime = "Mime0";

    int count = 0;
    if (pusher->Open(info) == 0) {
      char mem[1024 * 100];
      size_t nread;
      char *ptr;
      string fileName = pluginPath_ + "/libmodbus_driver.so";
      FILE *local = fopen(fileName.c_str(), "rb");
      if (!local) {
        cout << "open file " << fileName << " error" << endl;
        continue;
      }
      int rc = 0;
      do {
        nread = fread(mem, 1, sizeof(mem), local);
        if (nread <= 0) {
          break;
        }
        pusher->Write(mem, nread);
        count += nread;
      } while (true);

      pusher->Close();
      fclose(local);
    }
    cout << "write file count:" << count << endl;
    this_thread::sleep_for(10000ms);
  }
  pl_->BlobPusherDestory(pusher);
  cout << "testRun end" << endl;
}
}  // namespace xboard
}  // namespace xbrother