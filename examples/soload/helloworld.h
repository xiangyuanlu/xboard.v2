#pragma once

#include "base.h"

class A : public Base {
	public:
		A() {}
		~A() {}

		void f1();
		void f2();
		void f3();
};

#ifdef __cplusplus
extern "C" {
#endif
	Base * CreateBase();
#ifdef __cplusplus
}
#endif

