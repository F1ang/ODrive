#ifndef __FIBRE_BUFPTR_HPP
#define __FIBRE_BUFPTR_HPP

#include <stdlib.h>
#include <vector>

namespace fibre {

// 软件断言，expr 表示表达式
static inline bool soft_assert(bool expr) { return expr; } // TODO: implement

/**
 * @brief Holds a reference to a buffer and a length.
 * Since this class implements begin() and end(), you can use it with many
 * standard algorithms that operate on iterable objects.
 */
template<typename T>
struct generic_bufptr_t {
    using iterator = T*;
    using const_iterator = const T*;

    // 通用缓冲区指针t，begin 表示起点，length 表示长度
    generic_bufptr_t(T* begin, size_t length) : begin_(begin), end_(begin + length) {}

    // 通用缓冲区指针t，begin 表示起点，end 表示结束
    generic_bufptr_t(T* begin, T* end) : begin_(begin), end_(end) {}

    // 通用缓冲区指针t
    generic_bufptr_t() : begin_(nullptr), end_(nullptr) {}

    // 编译期索引
    template<size_t I>
    // 通用缓冲区指针t，begin 表示起点
    generic_bufptr_t(T (&begin)[I]) : generic_bufptr_t(begin, I) {}

    // 通用缓冲区指针t，vector 表示向量
    generic_bufptr_t(std::vector<typename std::remove_const<T>::type>& vector)
        : generic_bufptr_t(vector.data(), vector.size()) {}

    // 通用缓冲区指针t，vector 表示向量
    generic_bufptr_t(const std::vector<typename std::remove_const<T>::type>& vector)
        : generic_bufptr_t(vector.data(), vector.size()) {}

    // 通用缓冲区指针t，other 表示另一个对象
    generic_bufptr_t(const generic_bufptr_t<typename std::remove_const<T>::type>& other)
        : generic_bufptr_t(other.begin(), other.end()) {}

    // 编号
    generic_bufptr_t& operator+=(size_t num) {
        if (!soft_assert(num <= size())) {
            num = size();
        }
        begin_ += num;
        return *this;
    }

    generic_bufptr_t operator++(int) {
        generic_bufptr_t result = *this; // 操作结果
        *this += 1;
        return result;
    }

    T& operator*() {
        return *begin_;
    }

    // 取出，num 表示编号
    generic_bufptr_t take(size_t num) const {
        if (!soft_assert(num <= size())) {
            num = size();
        }
        generic_bufptr_t result = {begin_, num}; // 操作结果
        return result;
    }

    // 跳过，num 表示编号，processed_bytes 表示已处理字节
    generic_bufptr_t skip(size_t num, size_t* processed_bytes = nullptr) const {
        if (!soft_assert(num <= size())) {
            num = size();
        }
        if (processed_bytes)
            (*processed_bytes) += num;
        return {begin_ + num, end_};
    }

    // 大小
    size_t size() const {
        return end_ - begin_;
    }

    // 空
    bool empty() const {
        return size() == 0;
    }

    // 起点
    T*& begin() { return begin_; }
    // 结束
    T*& end() { return end_; }
    // 起点
    T* const & begin() const { return begin_; }
    // 结束
    T* const & end() const { return end_; }
    // 前端
    T& front() const { return *begin(); }
    // 返回
    T& back() const { return *(end() - 1); }
    // 索引
    T& operator[](size_t idx) { return *(begin() + idx); }

private:
    T* begin_; // 起点
    T* end_; // 结束
};

using cbufptr_t = generic_bufptr_t<const unsigned char>;
using bufptr_t = generic_bufptr_t<unsigned char>;

}

#endif // __FIBRE_BUFPTR_HPP
