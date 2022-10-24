#pragma once
#include <iostream>
#include <map>

#include "internal/app/event/processor.h"

namespace xbrother {
namespace xboard {
class IProcessor;
template <typename ProductType_t>
class IProcessorRegister {
 public:
  // 获取产品对象抽象接口
  virtual ProductType_t *CreateProcessor() = 0;

 protected:
  // 禁止外部构造和虚构, 子类的"内部"的其他函数可以调用
  IProcessorRegister() {}
  virtual ~IProcessorRegister() {}

 private:
  // 禁止外部拷贝和赋值操作
  IProcessorRegister(const IProcessorRegister &);
  const IProcessorRegister &operator=(const IProcessorRegister &);
};

template <typename ProductType_t>
class ProcessorFactory {
 public:
  // 获取工厂单例，工厂的实例是唯一的
  static ProcessorFactory<ProductType_t> &Instance() {
    static ProcessorFactory<ProductType_t> instance;
    return instance;
  }

  void RegisterProcessor(IProcessorRegister<ProductType_t> *registrar,
                         std::string name) {
    if (m_ProcessorRegistry.find(name) == m_ProcessorRegistry.end())
      m_ProcessorRegistry[name] = registrar;
  }

  // 根据名字name，获取对应具体的对象
  ProductType_t *GetProcessor(std::string name) {
    // 从map找到已经注册过的对象，并返回产品对象
    if (m_ProcessorRegistry.find(name) != m_ProcessorRegistry.end()) {
      return m_ProcessorRegistry[name]->CreateProcessor();
    }

    std::cout << "No Processor found for " << name << std::endl;

    return NULL;
  }

 private:
  // 禁止外部构造和虚构
  ProcessorFactory() {}
  ~ProcessorFactory() {}

  // 禁止外部拷贝和赋值操作
  ProcessorFactory(const ProcessorFactory &);
  const ProcessorFactory &operator=(const ProcessorFactory &);

  std::map<std::string, IProcessorRegister<ProductType_t> *>
      m_ProcessorRegistry;
};

template <typename ProductType_t, typename ProductImpl_t>
class ProcessorRegister : public IProcessorRegister<ProductType_t> {
 public:
  explicit ProcessorRegister(std::string name) {
    ProcessorFactory<ProductType_t>::Instance().RegisterProcessor(this, name);
  }
  ProductType_t *CreateProcessor() { return new ProductImpl_t(); }
};

/*template <typename ProcessortImpl>
class ProcessorFactory1 {
 public:
  ProcessorFactory1() {}
  ~ProcessorFactory1() {}
  static IProcessor *CreateProcess() { return new ProcessortImpl(); }
};*/

}  // namespace xboard
}  // namespace xbrother
