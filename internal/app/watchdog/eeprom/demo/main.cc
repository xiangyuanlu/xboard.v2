#include <cstring>
#include <iostream>

#include "eeprom.h"

#include "encrypt/Encrypt.h"

using namespace std;

int main(int argc, char *argv[]) {
	std::string sn;
	int r = GetSN(sn);
	if (r != 0) {
		cout << "get sn failed" << endl;
		return 0;
	}
	cout << sn << endl;

	bool b = CheckAuth("/xbrother/app");
	cout << "auth: " << b << endl;
	return 0;
}
