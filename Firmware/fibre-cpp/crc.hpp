#ifndef __CRC_HPP
#define __CRC_HPP

#include <stdint.h>
#include <limits.h>

// Calculates an arbitrary CRC for one byte.
// Adapted from https://barrgroup.com/Embedded-Systems/How-To/CRC-Calculation-C-Code
// 多项式
template<typename T, unsigned POLYNOMIAL>
// 计算循环冗余校验值，remainder 表示剩余部分，value 表示值
static T calc_crc(T remainder, uint8_t value) {
    constexpr T BIT_WIDTH = (CHAR_BIT * sizeof(T)); // 位宽度
    constexpr T TOPBIT = ((T)1 << (BIT_WIDTH - 1)); // 最高位
    
    // Bring the next byte into the remainder.
    remainder ^= (value << (BIT_WIDTH - 8));

    // Perform modulo-2 division, a bit at a time.
    // 位
    for (uint8_t bit = 8; bit; --bit) {
        if (remainder & TOPBIT) {
            remainder = (remainder << 1) ^ POLYNOMIAL;
        } else {
            remainder = (remainder << 1);
        }
    }

    return remainder;
}

// 多项式
template<typename T, unsigned POLYNOMIAL>
// 计算循环冗余校验值，remainder 表示剩余部分，buffer 表示缓冲区，length 表示长度
static T calc_crc(T remainder, const uint8_t* buffer, size_t length) {
    while (length--)
        remainder = calc_crc<T, POLYNOMIAL>(remainder, *(buffer++));
    return remainder;
}

// 多项式
template<unsigned POLYNOMIAL>
// 计算CRC8，remainder 表示剩余部分，value 表示值
static uint8_t calc_crc8(uint8_t remainder, uint8_t value) {
    return calc_crc<uint8_t, POLYNOMIAL>(remainder, value);
}

// 多项式
template<unsigned POLYNOMIAL>
// 计算累积计算的16位CRC校验值，remainder 表示剩余部分，value 表示值
static uint16_t calc_crc16(uint16_t remainder, uint8_t value) {
    return calc_crc<uint16_t, POLYNOMIAL>(remainder, value);
}

// 多项式
template<unsigned POLYNOMIAL>
// 计算CRC8，remainder 表示剩余部分，buffer 表示缓冲区，length 表示长度
static uint8_t calc_crc8(uint8_t remainder, const uint8_t* buffer, size_t length) {
    return calc_crc<uint8_t, POLYNOMIAL>(remainder, buffer, length);
}

// 多项式
template<unsigned POLYNOMIAL>
// 计算累积计算的16位CRC校验值，remainder 表示剩余部分，buffer 表示缓冲区，length 表示长度
static uint16_t calc_crc16(uint16_t remainder, const uint8_t* buffer, size_t length) {
    return calc_crc<uint16_t, POLYNOMIAL>(remainder, buffer, length);
}

#endif /* __CRC_HPP */
