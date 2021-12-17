#include <thread>
#include "third_party/libgo/libgo/coroutine.h"

co_mutex m;
int n = 0;

void f() {
	for (int i = 0; i < 10000; ++i) {
		std::lock_guard<co_mutex> lock(m);
		n += 1;
		printf("thread %d coroutine %d n %d\n", std::this_thread::get_id(), co_sched.GetCurrentTaskID(), n);
	}
	fflush(stdout);
}

int main(int argc, char *argv[]) {
	std::thread t([]{
		go f;
		go f;
		go f;
	});
	t.detach();

	std::thread t1(f);
	t1.detach();

	std::thread t2(f);
	t2.detach();

	std::thread t3(f);
	t3.detach();

	co_sched.Start(0, 0);
	return 0;
}

