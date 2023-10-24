#pragma once

#include <functional>
#include <memory>
#include <string>
#include <tuple>
#include <variant>
namespace drivers::foundation::cal {

/*
CalcEngine ：计算引擎，用于计算“解析函数”中的表达式。

一个数值测点实际值的完整计算过程为：
1）原始采集数据经过转换函数计算为 v
2）乘以变比系数(k), 转化为 x=v*k
3）经过解析函数处理成最后的实际数值 y=conv(x) ,conv为转换函数

数值符号说明：
x: 当前测点在经过转换函数计算过的数值
y1:第一个测点的实际数值
yN:第N个测点的实际数值 ,N为阿拉伯数字

CalcEngine 的使用方法

1）通过AddExpression 添加要计算的表达式 集合
2) Compile 将表达式进行编译
注意：1，2步骤不用重复执行
3）调用Compute计算测点的数值

!!!!注意：CalcEngine 非线程安全，多个线程调用Compute会出现问题。

为了节省内存，基于统一模板的设备可公用一个CalcEngine实例。
为了计算时效，


*/
class CalcEngine {
 public:
  virtual int AddExpression(const std::string& func) = 0;
  virtual int Compile() = 0;

  ///
  // expr :为要计算的表达式文本
  // vals: 为一个函数回调，用于获取指定索引i的测点yi的数值,当i==0
  // 是，要给出的是x即当前测点的X数值 return：返回一个测点的
  ///
  virtual std::tuple<double, int> Compute(const std::string& expr,
                                          std::function<std::variant<int64_t, double, std::string>(int)> vals) = 0;
};

std::shared_ptr<CalcEngine> CreateEngine(const std::string& mode);

}  // namespace drivers::foundation::cal