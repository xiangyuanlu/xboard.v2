#include <iostream>
#include <thread>

#include "mib_manager.h"
using namespace std;
using namespace xbrother::xboard;

int main() {
  auto ptr = MibManager::GetInstance();
  ptr->init();
  std::this_thread::sleep_for(std::chrono::seconds(300));
}