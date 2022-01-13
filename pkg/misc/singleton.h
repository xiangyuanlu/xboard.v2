#pragma once

#include "noncopyable.h"

namespace misc {

template <typename  T>
class Singleton : public NonCopyable
{
public:
    static T* GetInstance() {
        return m_pInstance_;
    }

private:
    static T* m_pInstance_;

};

template <typename T>
T* volatile Singleton<T>::m_pInstance_ = new T;

} // namespace misc