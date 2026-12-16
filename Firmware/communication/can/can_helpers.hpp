#pragma once

#include <stdint.h>
#include <algorithm>
#include <cstring>
#include <iterator>

struct can_Message_t {
    uint32_t id = 0x000; // CAN报文的仲裁标识符 | 11-bit max is 0x7ff, 29-bit max is 0x1FFFFFFF
    bool isExt = false; // 是否使用29位扩展标识符
    bool rtr = false; // 是否为CAN远程请求帧
    uint8_t len = 8; // 载荷的字节数
    uint8_t buf[8] = {0, 0, 0, 0, 0, 0, 0, 0}; // 保存CAN报文载荷的缓冲区
};

struct can_Signal_t {
    const uint8_t startBit; // 信号在CAN载荷中的起始位
    const uint8_t length; // 长度
    const bool isIntel; // 是否按Intel小端位序编码
    const float factor; // 系数
    const float offset; // 偏移
};

struct can_Cyclic_t {
    uint32_t cycleTime_ms; // 周期时间毫秒
    uint32_t lastTime_ms; // 上次时间毫秒
};

#include <iterator>
template <typename T>
// CAN获取信号，msg 表示报文，startBit 表示信号在CAN载荷中的起始位，length 表示长度
// isIntel 表示是否按Intel小端位序编码
constexpr T can_getSignal(can_Message_t msg, const uint8_t startBit, const uint8_t length, const bool isIntel)
{
    uint64_t tempVal = 0; // 温度数值
    uint64_t mask = length < 64 ? (1ULL << length) - 1ULL : -1ULL; // 位掩码或筛选掩码

    if (isIntel) {
        std::memcpy(&tempVal, msg.buf, sizeof(tempVal));
        tempVal = (tempVal >> startBit) & mask;
    } else {
        std::reverse(std::begin(msg.buf), std::end(msg.buf));
        std::memcpy(&tempVal, msg.buf, sizeof(tempVal));
        tempVal = (tempVal >> (64 - startBit - length)) & mask;
    }

    T retVal; // 返回值数值
    std::memcpy(&retVal, &tempVal, sizeof(T));
    return retVal;
}

template <typename T>
// CAN设置信号，msg 表示报文，val 表示数值，startBit 表示信号在CAN载荷中的起始位，length 表示长度
// isIntel 表示是否按Intel小端位序编码
constexpr void can_setSignal(can_Message_t &msg, const T &val, const uint8_t startBit, const uint8_t length, const bool isIntel)
{
    uint64_t valAsBits = 0; // 数值As位数
    std::memcpy(&valAsBits, &val, sizeof(val));

    uint64_t mask = length < 64 ? (1ULL << length) - 1ULL : -1ULL; // 位掩码或筛选掩码

    if (isIntel) {
        uint64_t data = 0; // 数据
        std::memcpy(&data, msg.buf, sizeof(data));

        data &= ~(mask << startBit);
        data |= valAsBits << startBit;

        std::memcpy(msg.buf, &data, sizeof(data));
    } else {
        uint64_t data = 0; // 数据
        std::reverse(std::begin(msg.buf), std::end(msg.buf));
        std::memcpy(&data, msg.buf, sizeof(data));

        data &= ~(mask << (64 - startBit - length));
        data |= valAsBits << (64 - startBit - length);

        std::memcpy(msg.buf, &data, sizeof(data));
        std::reverse(std::begin(msg.buf), std::end(msg.buf));
    }
}

template <typename T>
// CAN设置信号，msg 表示报文，val 表示数值，startBit 表示信号在CAN载荷中的起始位，length 表示长度
// isIntel 表示是否按Intel小端位序编码，factor 表示系数，offset 表示偏移
void can_setSignal(can_Message_t &msg, const T &val, const uint8_t startBit, const uint8_t length, const bool isIntel, const float factor,
                   const float offset)
{
    T scaledVal = static_cast<T>((val - offset) / factor); // 缩放后数值
    can_setSignal<T>(msg, scaledVal, startBit, length, isIntel);
}

template <typename T>
// CAN获取信号，msg 表示报文，startBit 表示信号在CAN载荷中的起始位，length 表示长度
// isIntel 表示是否按Intel小端位序编码，factor 表示系数，offset 表示偏移
float can_getSignal(can_Message_t msg, const uint8_t startBit, const uint8_t length, const bool isIntel, const float factor, const float offset)
{
    T retVal = can_getSignal<T>(msg, startBit, length, isIntel); // 返回值数值
    return (retVal * factor) + offset;
}

template <typename T>
// CAN获取信号，msg 表示报文，signal 表示信号
float can_getSignal(can_Message_t msg, const can_Signal_t &signal)
{
    return can_getSignal<T>(msg, signal.startBit, signal.length, signal.isIntel, signal.factor, signal.offset);
}

template <typename T>
// CAN设置信号，msg 表示报文，val 表示数值，signal 表示信号
void can_setSignal(can_Message_t &msg, const T &val, const can_Signal_t &signal)
{
    can_setSignal(msg, val, signal.startBit, signal.length, signal.isIntel, signal.factor, signal.offset);
}