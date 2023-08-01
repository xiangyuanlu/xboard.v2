// 使用宏定义减小属性定义的工作量，要求所有使用到该属性的变量名统一
// 如属性信号类型配置变量名为SignalType,则索引方法也为SignalType()

#ifndef INDEXER_MACRO_DEFINE_H
#define INDEXER_MACRO_DEFINE_H

#include <string>
#include <unordered_map>

// 索引器声明
#define INDEXER_MEMBER_DEFINE(VAR) \
 public:                           \
  int VAR() { return m_##VAR; }    \
                                   \
 private:                          \
  int m_##VAR;

//索引器赋值，索引map变量名需声明为sourceIndex
#define INDEXER_MEMBER_ASSIGN_1(VAR)                  \
  auto m_##VAR##It = sourceIndex.find(#VAR);          \
  if (m_##VAR##It == sourceIndex.end()) return false; \
  m_##VAR = m_##VAR##It->second;

//索引器赋值，指定索引map变量名
#define INDEXER_MEMBER_ASSIGN_2(VAR, SOURCE)     \
  auto m_##VAR##It = SOURCE.find(#VAR);          \
  if (m_##VAR##It == SOURCE.end()) return false; \
  m_##VAR = m_##VAR##It->second;

#endif