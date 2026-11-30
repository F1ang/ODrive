#pragma once

#include <stdint.h>
#include <limits>
#include <algorithm>
#include <array>
#include <tuple>
#include <cmath>

/**
 * @brief Flash size register address
 */
#define ID_FLASH_ADDRESS (0x1FFF7A22)  // 标识符闪存地址

/**
 * @brief Device ID register address
 */
#define ID_DBGMCU_IDCODE (0xE0042000)  // 标识符DBGMCUIDCODE

/**
 * "Returns" the device signature
 *
 * Possible returns:
 *    - 0x0413: STM32F405xx/07xx and STM32F415xx/17xx)
 *    - 0x0419: STM32F42xxx and STM32F43xxx
 *    - 0x0423: STM32F401xB/C
 *    - 0x0433: STM32F401xD/E
 *    - 0x0431: STM32F411xC/E
 *
 * Returned data is in 16-bit mode, but only bits 11:0 are valid, bits 15:12 are always 0.
 * Defined as macro
 */
#define STM_ID_GetSignature() ((*(uint16_t *)(ID_DBGMCU_IDCODE)) & 0x0FFF)  // STM标识符获取签名

/**
 * "Returns" the device revision
 *
 * Revisions possible:
 *    - 0x1000: Revision A
 *    - 0x1001: Revision Z
 *    - 0x1003: Revision Y
 *    - 0x1007: Revision 1
 *    - 0x2001: Revision 3
 *
 * Returned data is in 16-bit mode.
 */
#define STM_ID_GetRevision() (*(uint16_t *)(ID_DBGMCU_IDCODE + 2))  // STM标识符获取修订号

/**
* "Returns" the Flash size
*
* Returned data is in 16-bit mode, returned value is flash size in kB (kilo bytes).
*/
#define STM_ID_GetFlashSize() (*(uint16_t *)(ID_FLASH_ADDRESS))  // STM标识符获取闪存大小

#ifdef M_PI
#undef M_PI
#endif

// Math Constants
constexpr float M_PI = 3.14159265358979323846f; // 圆周率常数
constexpr float one_by_sqrt3 = 0.57735026919f; // 一by平方根3
constexpr float two_by_sqrt3 = 1.15470053838f; // twoby平方根3
constexpr float sqrt3_by_2 = 0.86602540378f; // 平方根3by2

// Function prototypes for implementations in utils.cpp
std::tuple<float, float, float, bool> SVM(float alpha, float beta); // 根据αβ调制量计算三相PWM边沿时刻，alpha 表示静止坐标系的α分量，beta 表示静止坐标系的β分量
float fast_atan2(float y, float x); // 快速反正切2，y 表示模运算的周期，x 表示参与运算的输入值
uint32_t deadline_to_timeout(uint32_t deadline_ms); // 截止时间到超时，deadline_ms 表示截止时间毫秒
uint32_t timeout_to_deadline(uint32_t timeout_ms); // 超时到截止时间，timeout_ms 表示超时毫秒
int is_in_the_future(uint32_t time_ms); // 是否inthe异步结果，time_ms 表示时间毫秒
uint32_t micros(void); // 微秒
void delay_us(uint32_t us); // 延时微秒，us 表示微秒

extern "C" {
float our_arm_sin_f32(float x); // 本地使能正弦f32，x 表示参与运算的输入值
float our_arm_cos_f32(float x); // 本地使能余弦f32，x 表示参与运算的输入值
}

// ----------------
// Inline functions

template<typename T>
// 平方，x 表示参与运算的输入值
constexpr T SQ(const T& x){
    return x * x;
}

/**
 * @brief Small helper to make array with known size
 * in contrast to initializer lists the number of arguments
 * has to match exactly. Whereas initializer lists allow
 * less arguments.
 */
template <class T, class... Tail>
// 创建数组，head 表示头部
std::array<T, 1 + sizeof...(Tail)> make_array(T head, Tail... tail) {
    return std::array<T, 1 + sizeof...(Tail)>({head, tail...});
}

// To allow use of -ffast-math we need to have a special check for nan
// that bypasses the "ignore nan" flag
__attribute__((optimize("-fno-finite-math-only")))
// 是否非数，x 表示参与运算的输入值
inline bool is_nan(float x) {
    return __builtin_isnan(x);
}

// Round to integer
// Default rounding mode: round to nearest
// 四舍五入int，x 表示参与运算的输入值
inline int round_int(float x) {
#ifdef __arm__
    int res; // 结果
    asm("vcvtr.s32.f32   %[res], %[x]"
        : [res] "=X" (res)
        : [x] "w" (x) );
    return res;
#else
    return (int)nearbyint(x);
#endif
}

// Wrap value to range.
// With default rounding mode (round to nearest),
// the result will be in range -y/2 to y/2
// 折返模数范围，x 表示参与运算的输入值，y 表示模运算的周期
inline float wrap_pm(float x, float y) {
#ifdef FPU_FPV4
    float intval = (float)round_int(x / y); // 整数值
#else
    float intval = nearbyintf(x / y); // 整数值
#endif
    return x - intval * y;
}

// Same as fmodf but result is positive and y must be positive
// fmodf位置，x 表示参与运算的输入值，y 表示模运算的周期
inline float fmodf_pos(float x, float y) {
    float res = wrap_pm(x, y); // 结果
    if (res < 0) res += y;
    return res;
}

// 折返模数范围PI，x 表示参与运算的输入值
inline float wrap_pm_pi(float x) {
    return wrap_pm(x, 2 * M_PI);
}

// Evaluate polynomials in an efficient way
// coeffs[0] is highest order, as per numpy.polyfit
// p(x) = coeffs[0] * x^deg + ... + coeffs[deg], for some degree "deg"
// horner多项式求值，x 表示参与运算的输入值，coeffs 表示系数，count 表示计数
inline float horner_poly_eval(float x, const float *coeffs, size_t count) {
    float result = 0.0f; // 操作结果
    // 索引
    for (size_t idx = 0; idx < count; ++idx)
        result = (result * x) + coeffs[idx];
    return result;
}

// Modulo (as opposed to remainder), per https://stackoverflow.com/a/19288271
// 调制量，dividend 表示被除数，divisor 表示除数
inline int mod(const int dividend, const int divisor){
    int r = dividend % divisor; // 初值为 dividend % divisor
    if (r < 0) r += divisor;
    return r;
}
