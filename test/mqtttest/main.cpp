#include <dlfcn.h>
#include <sys/time.h>

#include <chrono>
#include <iostream>
#include <thread>
#include <vector>

#include "internal/pkg/proto/north/north.pb.h"
#include "pkg/boarddef/platform.h"
#include "pkg/util/log/log.h"

using internal::pkg::proto::north::XnorthOption;

inline int64_t getCurTime_ms() {
  timeval tv;
  gettimeofday(&tv, 0);
  return (int64_t)tv.tv_sec * 1000 + (int64_t)tv.tv_usec / 1000;
}

class INorthPlatform;

typedef int (*UPD_OPT)(const XnorthOption&);
typedef int (*INIT)(INorthPlatform*);
typedef int (*PUSH_VALUE)(SpotValue&, std::vector<SpotValue>&);
typedef int (*START)(const XnorthOption&);
typedef int (*STOP)(const XnorthOption&);

int main(int argc, char* argv[]) {
  std::cout << "argv[1]:" << argv[1] << std::endl;

  //注册启动日志
  xbrother::log::getLog().installLog("./", "testRun.log", "testDebug.log", 3, 5, "MB", "info", 10000000, "test");

  std::string logbegin = "begin";
  Info("test log: {}", logbegin);

  std::string so_path = argv[1];
  auto handle = dlopen(so_path.c_str(), RTLD_LAZY);
  if (handle == NULL) {
    printf("dlopen failed:%s\n", dlerror());
    return -1;
  } else {
    printf("dlopen success\n");
  }

  INIT InitNorth = (INIT)dlsym(handle, "InitNorth");
  if (InitNorth == NULL) {
    printf("dlsym InitNorth failed:%s\n", dlerror());
    if (handle) dlclose(handle);
    return -1;
  } else {
    printf("dlsym Init success\n");
  }
  InitNorth(nullptr);

  return 0;

  std::cout << "==================UpdateOption================" << std::endl;
  UPD_OPT UpdateOption = (UPD_OPT)dlsym(handle, "UpdateOption");
  if (UpdateOption == NULL) {
    printf("dlsym UpdateOption failed:%s\n", dlerror());
    if (handle) dlclose(handle);
    return -1;
  } else {
    printf("dlsym UpdateOption Init success\n");
  }

  XnorthOption xo;
  xo.set_guid("12345");
  xo.set_target("192.168.29.90:6700");
  xo.set_name("aaa");
  xo.set_timingpush(0);
  xo.set_pushinterval(1);
  xo.set_breakpoint(1);
  xo.set_continuetime(1);

  UpdateOption(xo);

  std::cout << "==================StartOption================" << std::endl;
  START StartOption = (START)dlsym(handle, "StartOption");
  if (StartOption == NULL) {
    printf("dlsym StartOption failed:%s\n", dlerror());
    if (handle) dlclose(handle);
    return -1;
  } else {
    printf("dlsym StartOption Init success\n");
  }

  std::cout << "==================StopOption================" << std::endl;
  STOP StopOption = (STOP)dlsym(handle, "StopOption");
  if (StopOption == NULL) {
    printf("dlsym StopOption failed:%s\n", dlerror());
    if (handle) dlclose(handle);
    return -1;
  } else {
    printf("dlsym StopOption Init success\n");
  }

  std::this_thread::sleep_for(std::chrono::milliseconds(10000));

  std::cout << "==================PushValue================" << std::endl;
  PUSH_VALUE PushValue = (PUSH_VALUE)dlsym(handle, "PushValue");
  if (PushValue == NULL) {
    printf("dlsym PushValue failed:%s\n", dlerror());
    if (handle) dlclose(handle);
    return -1;
  } else {
    printf("dlsym Init success\n");
  }

  //发送数据
  SpotValue header("0_2_1_600_0", std::to_string(80.123456), XbrotherStatus::Normal, 1111122222);
  std::vector<SpotValue> body;
  // body.reserve(200);
  for (int i = 0; i < 1; i++) {
    body.emplace_back("0_2_1_600_0", std::to_string(80.123456 + i), XbrotherStatus::Normal, 1111122222 + i);
  }

  int begintime = 0;
  int endtime = 0;
  int count = 0;
  int allCount = 0;
  while (1) {
    if (count == 0) {
      begintime = getCurTime_ms();
    }
    count++;
    allCount++;

    // push data
    // int ret = PushValue(header, body);

    if (allCount % 400 == 0) {
      std::cout << "--------------------------StopOption" << std::endl;
      StopOption(xo);
    } else if (allCount % 900 == 0) {
      std::cout << "--------------------------StartOption" << std::endl;
      StartOption(xo);
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    if (count == 20) {
      SpotValue header("0_2_1_600_0", std::to_string(80.123456), XbrotherStatus::StopCollect, 1111122222);
      std::vector<SpotValue> body;
      // body.reserve(200);
      for (int i = 0; i < 300; i++) {
        body.emplace_back("0_2_1_600_0", std::to_string(80.123456 + i), XbrotherStatus::StopCollect, 1111122222 + i);
      }
      // PushValue(header, body);
      count = 0;
      endtime = getCurTime_ms();
      std::cout << "===========================usetime:" << std::to_string(endtime - begintime) << std::endl;
      // break;
    }
  }

  // if (handle) dlclose(handle);

  std::cout << "sleep...begin" << std::endl;
  while (1) {
    std::this_thread::sleep_for(std::chrono::milliseconds(30000));  //优先等测点重传
  }

  std::cout << "sleep...end" << std::endl;

  return 0;
}