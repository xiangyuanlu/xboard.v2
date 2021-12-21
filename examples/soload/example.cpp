#include <string>
#include <string.h>
#include <dlfcn.h>
#include "base.h"

using namespace std;

typedef Base *(*CREATE_FUNC)();

int main(int argc, char *argv[]) {
	string so_path = "./libhelloworld.so";
	string cmd = "nm -C " + so_path;
	FILE * fp = popen(cmd.c_str(), "r");
	if (fp == NULL) {
		printf("popen %s failed\n", cmd.c_str());
		return -1;
	}
	char line[256] = {0};
	int count = 0;
	char * pos = NULL;
	while (!feof(fp)) {
		fgets(line, sizeof(line), fp);
		if ((pos = strcasestr(line, " T ")) && strstr(pos, "::f1")) ++count;
		if ((pos = strcasestr(line, " T ")) && strstr(pos, "::f2")) ++count;
		if ((pos = strcasestr(line, " T ")) && strstr(pos, "::f3")) ++count;
		if ((pos = strcasestr(line, " T ")) && strstr(pos, "CreateBase")) ++count;
	}
	pclose(fp);

	if (count < 4) {
		printf("some function %d is not realize\n", count);
		return -1;
	}

	auto handle = dlopen(so_path.c_str(), RTLD_LAZY);
	if (handle == NULL) {
		printf("dlopen failed\n");
		return -1;
	}

	CREATE_FUNC CreateBase = (CREATE_FUNC)dlsym(handle, "CreateBase");
	if (CreateBase == NULL) {
		printf("dlsym CreateBase failed:%s\n", dlerror());
		if (handle) dlclose(handle);
		return -1;
	}

	Base * objA = CreateBase();
	if (objA == NULL) {
		printf("CreateBase failed\n");
		if (handle) dlclose(handle);
		return -1;
	}

	objA->f1();
	objA->f2();
	
	try {
		objA->f3();
	} catch(...) {
		printf("catch exception\n");
		if (handle) dlclose(handle);
		return -1;
	}

	if (handle) dlclose(handle);
	return 0;
}

