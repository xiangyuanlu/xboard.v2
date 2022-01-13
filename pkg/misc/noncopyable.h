#pragma once

namespace misc {

class NonCopyable {
    NonCopyable(const NonCopyable&) = delete;
    NonCopyable(const NonCopyable&&) = delete;
    const NonCopyable& operator= (const NonCopyable&) = delete;

protected:
    NonCopyable() = default;
    virtual ~NonCopyable() = default;
};

} // namespace misc