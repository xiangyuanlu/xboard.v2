#include <stdio.h>
#include "helloworld.h"

void A::f1() {
	printf("f1\n");
}

void A::f2() {
	printf("f2\n");
}

void A::f3() {
	printf("f3\n");
}

Base * CreateBase() {
	return new A();
}
