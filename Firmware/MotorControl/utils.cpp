
#include <utils.hpp>
#include <board.h>


// Compute rising edge timings (0.0 - 1.0) as a function of alpha-beta
// as per the magnitude invariant clarke transform
// The magnitude of the alpha-beta vector may not be larger than sqrt(3)/2
// Returns true on success, and false if the input was out of range
// 根据αβ调制量计算三相PWM边沿时刻，alpha 表示静止坐标系的α分量，beta 表示静止坐标系的β分量
std::tuple<float, float, float, bool> SVM(float alpha, float beta) {
    float tA, tB, tC; // tA 为A相PWM边沿时刻，tB 为B相PWM边沿时刻，tC 为C相PWM边沿时刻
    int Sextant; // 调制矢量所在的六分之一扇区

    if (beta >= 0.0f) {
        if (alpha >= 0.0f) {
            //quadrant I
            if (one_by_sqrt3 * beta > alpha)
                Sextant = 2; //sextant v2-v3
            else
                Sextant = 1; //sextant v1-v2
        } else {
            //quadrant II
            if (-one_by_sqrt3 * beta > alpha)
                Sextant = 3; //sextant v3-v4
            else
                Sextant = 2; //sextant v2-v3
        }
    } else {
        if (alpha >= 0.0f) {
            //quadrant IV
            if (-one_by_sqrt3 * beta > alpha)
                Sextant = 5; //sextant v5-v6
            else
                Sextant = 6; //sextant v6-v1
        } else {
            //quadrant III
            if (one_by_sqrt3 * beta > alpha)
                Sextant = 4; //sextant v4-v5
            else
                Sextant = 5; //sextant v5-v6
        }
    }

    switch (Sextant) {
        // sextant v1-v2
        case 1: {
            // Vector on-times
            float t1 = alpha - one_by_sqrt3 * beta; // 第一个基本矢量的归一化作用时间
            float t2 = two_by_sqrt3 * beta; // 第二个基本矢量的归一化作用时间

            // PWM timings
            tA = (1.0f - t1 - t2) * 0.5f;
            tB = tA + t1;
            tC = tB + t2;
        } break;

        // sextant v2-v3
        case 2: {
            // Vector on-times
            float t2 = alpha + one_by_sqrt3 * beta; // 第二个基本矢量的归一化作用时间
            float t3 = -alpha + one_by_sqrt3 * beta; // 第三个基本矢量的归一化作用时间

            // PWM timings
            tB = (1.0f - t2 - t3) * 0.5f;
            tA = tB + t3;
            tC = tA + t2;
        } break;

        // sextant v3-v4
        case 3: {
            // Vector on-times
            float t3 = two_by_sqrt3 * beta; // 第三个基本矢量的归一化作用时间
            float t4 = -alpha - one_by_sqrt3 * beta; // 第四个基本矢量的归一化作用时间

            // PWM timings
            tB = (1.0f - t3 - t4) * 0.5f;
            tC = tB + t3;
            tA = tC + t4;
        } break;

        // sextant v4-v5
        case 4: {
            // Vector on-times
            float t4 = -alpha + one_by_sqrt3 * beta; // 第四个基本矢量的归一化作用时间
            float t5 = -two_by_sqrt3 * beta; // 第五个基本矢量的归一化作用时间

            // PWM timings
            tC = (1.0f - t4 - t5) * 0.5f;
            tB = tC + t5;
            tA = tB + t4;
        } break;

        // sextant v5-v6
        case 5: {
            // Vector on-times
            float t5 = -alpha - one_by_sqrt3 * beta; // 第五个基本矢量的归一化作用时间
            float t6 = alpha - one_by_sqrt3 * beta; // 第六个基本矢量的归一化作用时间

            // PWM timings
            tC = (1.0f - t5 - t6) * 0.5f;
            tA = tC + t5;
            tB = tA + t6;
        } break;

        // sextant v6-v1
        case 6: {
            // Vector on-times
            float t6 = -two_by_sqrt3 * beta; // 第六个基本矢量的归一化作用时间
            float t1 = alpha + one_by_sqrt3 * beta; // 第一个基本矢量的归一化作用时间

            // PWM timings
            tA = (1.0f - t6 - t1) * 0.5f;
            tC = tA + t1;
            tB = tC + t6;
        } break;
    }

    // 结果有效
    bool result_valid =
            tA >= 0.0f && tA <= 1.0f
         && tB >= 0.0f && tB <= 1.0f
         && tC >= 0.0f && tC <= 1.0f;
    return {tA, tB, tC, result_valid};
}

// based on https://math.stackexchange.com/a/1105038/81278
// 快速反正切2，y 为y坐标分量，x 为x坐标分量
float fast_atan2(float y, float x) {
    // a := min (|x|, |y|) / max (|x|, |y|)
    float abs_y = std::abs(y); // 绝对值y
    float abs_x = std::abs(x); // 绝对值x
    // inject FLT_MIN in denominator to avoid division by zero
    float a = std::min(abs_x, abs_y) / (std::max(abs_x, abs_y) + std::numeric_limits<float>::min()); // 较小坐标幅值与较大坐标幅值的比值
    // s := a * a
    float s = a * a; // 初值为 a * a
    // r := ((-0.0464964749 * s + 0.15931422) * s - 0.327622764) * s * a + a
    float r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a; // 初值为 ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a
    // if |y| > |x| then r := 1.57079637 - r
    if (abs_y > abs_x)
        r = 1.57079637f - r;
    // if x < 0 then r := 3.14159274 - r
    if (x < 0.0f)
        r = 3.14159274f - r;
    // if y < 0 then r := -r
    if (y < 0.0f)
        r = -r;

    return r;
}

// @brief: Returns how much time is left until the deadline is reached.
// If the deadline has already passed, the return value is 0 (except if
// the deadline is very far in the past)
// 截止时间到超时，deadline_ms 表示截止时间毫秒
uint32_t deadline_to_timeout(uint32_t deadline_ms) {
    uint32_t now_ms = (uint32_t)((1000ull * (uint64_t)osKernelSysTick()) / osKernelSysTickFrequency); // 当前时刻毫秒
    uint32_t timeout_ms = deadline_ms - now_ms; // 超时毫秒
    return (timeout_ms & 0x80000000) ? 0 : timeout_ms;
}

// @brief: Converts a timeout to a deadline based on the current time.
// 超时到截止时间，timeout_ms 表示超时毫秒
uint32_t timeout_to_deadline(uint32_t timeout_ms) {
    uint32_t now_ms = (uint32_t)((1000ull * (uint64_t)osKernelSysTick()) / osKernelSysTickFrequency); // 当前时刻毫秒
    return now_ms + timeout_ms;
}

// @brief: Returns a non-zero value if the specified system time (in ms)
// is in the future or 0 otherwise.
// If the time lies far in the past this may falsely return a non-zero value.
// 是否inthe异步结果，time_ms 表示时间毫秒
int is_in_the_future(uint32_t time_ms) {
    return deadline_to_timeout(time_ms);
}

// @brief: Returns number of microseconds since system startup
// 微秒
uint32_t micros(void) {
    register uint32_t ms, cycle_cnt; // ms 表示毫秒，cycle_cnt 表示周期计数
    do {
        ms = HAL_GetTick();
        cycle_cnt = TIM_TIME_BASE->CNT;
     } while (ms != HAL_GetTick());

    return (ms * 1000) + cycle_cnt;
}

// @brief: Busy wait delay for given amount of microseconds (us)
// 延时微秒，us 表示微秒
void delay_us(uint32_t us)
{
    uint32_t start = micros(); // 启动
    while (micros() - start < (uint32_t) us) {
        asm volatile ("nop");
    }
}

