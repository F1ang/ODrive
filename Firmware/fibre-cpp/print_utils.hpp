#ifndef __FIBRE_PRINT_UTILS_HPP
#define __FIBRE_PRINT_UTILS_HPP

#include <string>
#include <ostream>
#include <fibre/bufptr.hpp>

namespace fibre {

template<typename T>
// 十六进制位数
constexpr size_t hex_digits() {
    return (std::numeric_limits<T>::digits + 3) / 4;
}

/* @brief Converts a hexadecimal digit to a uint8_t.
* @param output If not null, the digit's value is stored in this output
* Returns true if the char is a valid hex digit, false otherwise
*/
// 十六进制数位到字节，ch 表示通道，output 表示输出
static inline bool hex_digit_to_byte(char ch, uint8_t* output) {
    uint8_t nil_output = 0; // nil输出
    if (!output)
        output = &nil_output;
    if (ch >= '0' && ch <= '9')
        return (*output) = ch - '0', true;
    if (ch >= 'a' && ch <= 'f')
        return (*output) = ch - 'a' + 10, true;
    if (ch >= 'A' && ch <= 'F')
        return (*output) = ch - 'A' + 10, true;
    return false;
}

/* @brief Converts a hex string to an integer
* @param output If not null, the result is stored in this output
* Returns true if the string represents a valid hex value, false otherwise.
*/
template<typename TInt>
// 十六进制字符串到int，str 表示字符串，length 表示长度，output 表示输出
bool hex_string_to_int(const char * str, size_t length, TInt* output) {
    constexpr size_t N_DIGITS = hex_digits<TInt>(); // N位数
    TInt result = 0; // 操作结果
    if (length > N_DIGITS)
        length = N_DIGITS;
    // 当前迭代的索引
    for (size_t i = 0; i < length && str[i]; i++) {
        uint8_t digit = 0; // 数位
        if (!hex_digit_to_byte(str[i], &digit))
            return false;
        result <<= 4;
        result += digit;
    }
    if (output)
        *output = result;
    return true;
}

template<typename TInt>
// 十六进制字符串到int，str 表示字符串，output 表示输出
bool hex_string_to_int(const char * str, TInt* output) {
    return hex_string_to_int<TInt>(str, hex_digits<TInt>(), output);
}

// I计数
template<typename TInt, size_t ICount>
// 十六进制字符串到int自动重装载值，str 表示字符串，length 表示长度，output 表示输出
bool hex_string_to_int_arr(const char * str, size_t length, TInt (&output)[ICount]) {
    // 当前迭代的索引
    for (size_t i = 0; i < ICount; i++) {
        if (!hex_string_to_int<TInt>(&str[i * hex_digits<TInt>()], &output[i]))
            return false;
    }
    return true;
}

// I计数
template<typename TInt, size_t ICount>
// 十六进制字符串到int自动重装载值，str 表示字符串，output 表示输出
bool hex_string_to_int_arr(const char * str, TInt (&output)[ICount]) {
    return hex_string_to_int_arr(str, hex_digits<TInt>() * ICount, output);
}

// TODO: move to print_utils.hpp
template<typename T>
class HexPrinter {
public:
    // 初始化十六进制打印函数实例，val 表示数值，prefix 表示前缀
    HexPrinter(T val, bool prefix) : val_(val) /*, prefix_(prefix)*/ {
        const char digits[] = "0123456789abcdef"; // 位数
        size_t prefix_length = prefix ? 2 : 0; // 前缀长度
        if (prefix) {
            str[0] = '0';
            str[1] = 'x';
        }
        str[prefix_length + hex_digits<T>()] = '\0';
        
        // 当前迭代的索引
        for (size_t i = 0; i < hex_digits<T>(); ++i) {
            str[prefix_length + hex_digits<T>() - i - 1] = digits[val & 0xf];
            val >>= 4;
        }
    }
    // 到字符串
    std::string to_string() const { return str; }
    // 到字符串，buf 表示缓冲区
    void to_string(char* buf) const {
        // 当前迭代的索引
        for (size_t i = 0; (i < sizeof(str)) && str[i]; ++i)
            buf[i] = str[i];
    }

    T val_; // 数值
    //bool prefix_;
    // 字符串
    char str[hex_digits<T>() + 3]; // 3 additional characters 0x and \0
};

template<typename T>
// 执行operator，stream 表示数据流，printer 表示打印函数
std::ostream& operator<<(std::ostream& stream, const HexPrinter<T>& printer) {
    // TODO: specialize for char
    return stream << printer.to_string();
}

template<typename T>
// as十六进制，val 表示数值，prefix 表示前缀
HexPrinter<T> as_hex(T val, bool prefix = true) { return HexPrinter<T>(val, prefix); }

template<typename T>
class HexArrayPrinter {
public:
    // 初始化十六进制数组打印函数实例，ptr 表示指针，length 表示长度
    HexArrayPrinter(T* ptr, size_t length) : ptr_(ptr), length_(length) {}
    T* ptr_; // 指针
    size_t length_; // 长度
};

template<typename TStream, typename T>
// 执行operator，stream 表示数据流，printer 表示打印函数
TStream& operator<<(TStream& stream, const HexArrayPrinter<T>& printer) {
    // 位置
    for (size_t pos = 0; pos < printer.length_; ++pos) {
        stream << " " << as_hex(printer.ptr_[pos]);
        if (((pos + 1) % 16) == 0)
            stream << "\n";
    }
    return stream;
}

// I长度
template<typename T, size_t ILength>
// as十六进制，val 表示数值
HexArrayPrinter<T> as_hex(T (&val)[ILength]) { return HexArrayPrinter<T>(val, ILength); }

template<typename T>
// as十六进制，buffer 表示缓冲区
HexArrayPrinter<T> as_hex(generic_bufptr_t<T> buffer) { return HexArrayPrinter<T>(buffer.begin(), buffer.size()); }

}

#endif // __FIBRE_PRINT_UTILS_HPP