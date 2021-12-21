#pragma once

class Base {
	public:
		Base() {}
		virtual ~Base() {}

		virtual void f1() = 0;
		virtual void f2() = 0;
		virtual void f3() = 0;
};

