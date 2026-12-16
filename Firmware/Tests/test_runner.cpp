

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#define DOCTEST_CONFIG_TREAT_CHAR_STAR_AS_STRING
#define DOCTEST_CONFIG_USE_STD_HEADERS
#define DOCTEST_CONFIG_NO_TRY_CATCH_IN_ASSERTS
#define DOCTEST_CONFIG_NO_EXCEPTIONS
#define DOCTEST_CONFIG_NO_WINDOWS_SEH
#define DOCTEST_CONFIG_NO_POSIX_SIGNALS
// #define DOCTEST_CONFIG_VOID_CAST_EXPRESSIONS

#include <doctest.h>

using std::cout;
using std::endl;

TEST_SUITE("delta_enc")
{
    // Modulo (as opposed to remainder), per https://stackoverflow.com/a/19288271
    // 调制量，dividend 表示被除数，divisor 表示除数
    int mod(int dividend, int divisor)
    {
        int r = dividend % divisor; // 初值为 dividend % divisor
        return (r < 0) ? (r + divisor) : r;
    }

    // 获取增量，pos_abs 表示位置绝对值，count_in_cpr 表示单圈内的编码器计数，cpr 表示每转计数
    int getDelta(int pos_abs, int count_in_cpr, int cpr)
    {
        int delta_enc = pos_abs - count_in_cpr; // 增量编码器
        delta_enc = mod(delta_enc, cpr);
        if (delta_enc > (cpr / 2))
            delta_enc -= cpr;
        return delta_enc;
    }

    // 验证负操作数取模后仍落在预期范围内
    TEST_CASE("mod")
    {
        int cpr = 1000; // 每转计数

        // Check moves around 0
        CHECK(getDelta(1, 0, cpr) == 1);
        CHECK(getDelta(0, 1, cpr) == -1);
        CHECK(getDelta(999, 0, cpr) == -1);
        CHECK(getDelta(50, 650, cpr) == 400);
        CHECK(getDelta(650, 50, cpr) == -400);
        CHECK(getDelta(50, 500, cpr) == -450);
        CHECK(getDelta(500, 50, cpr) == 450);

        // Test moving a distance larger than cpr / 2
        CHECK(getDelta(950, 450, cpr) == 500);
        CHECK(getDelta(451, 950, cpr) == -499);
        CHECK(getDelta(450, 950, cpr) == 500);

        // Test handling around mid-point
        CHECK(getDelta(501, 499, cpr) == 2);
        CHECK(getDelta(499, 501, cpr) == -2);
        CHECK(getDelta(550, 450, cpr) == 100);
        CHECK(getDelta(450, 550, cpr) == -100);
    }
}

TEST_SUITE("velLimiter")
{
// Velocity limiting in current mode
#include <algorithm>
    using doctest::Approx;

    // 根据速度反馈和速度上限约束转矩，vel_limit 表示速度上限，vel_estimate 表示估算速度
    // vel_gain 表示速度环比例增益，Iq 为q轴电流
    auto limitVel(float vel_limit, float vel_estimate, float vel_gain, float Iq)
    {
        float Imax = (vel_limit - vel_estimate) * vel_gain; // 电流上限
        float Imin = (-vel_limit - vel_estimate) * vel_gain; // 与当前速度约束相容的电流下界
        return std::clamp(Iq, Imin, Imax);
    }

    // 验证速度限幅对电流指令的约束
    TEST_CASE("limit Vel")
    {
        CHECK(limitVel(0, 0, 0, 0) == 0.0f);
        CHECK(limitVel(1000.0f, 1.0f, 0.0f, 0.0f) == 0.0f);
        CHECK(limitVel(1000.0f, 500.0f, 1.0f, 1.0f) == 1.0f);
        CHECK(limitVel(1000.0f, 500.0f, 1.0f, -20.0f) == -20.0f);
        CHECK(limitVel(1000.0f, 999.0f, 1.0f, 2.0f) == 1.0f);
        CHECK(limitVel(1000.0f, 999.0f, 1.0f, -5.0f) == -5.0f);
        CHECK(limitVel(1000.0f, -999.0f, 1.0f, -5.0f) == -1.0f);
        CHECK(limitVel(1000.0f, -999.0f, 1.0f, 5.0f) == 5.0f);
        CHECK(limitVel(1000.0f, 0.0f, 1.0f, 1.0f) == 1.0f);
        CHECK(limitVel(1000.0f, 0.0f, 1.0f, -1.0f) == -1.0f);
    }

    // 验证加速过程中的速度斜坡
    TEST_CASE("Accelerating")
    {
        CHECK(limitVel(200000.0f, 195000.0f, 5.0E-4f, 30.0f) == 2.5f);
        CHECK(limitVel(200000.0f, 205000.0f, 5.0E-4f, 30.0f) == -2.5f);
        CHECK(limitVel(200000.0f, -195000.0f, 5.0E-4, -30.0f) == -2.5f);
        CHECK(limitVel(200000.0f, -205000.0f, 5.0E-4f, -30.0f) == 2.5f);
    }

    // 验证减速过程中的速度斜坡
    TEST_CASE("Decelerating")
    {
        CHECK(limitVel(200000.0f, 195000.0f, 5.0E-4f, -30.0f) == -30.0f);
        CHECK(limitVel(200000.0f, 205000.0f, 5.0E-4f, -30.0f) == -30.0f);
        CHECK(limitVel(200000.0f, -195000.0f, 5.0E-4, 30.0f) == 30.0f);
        CHECK(limitVel(200000.0f, -205000.0f, 5.0E-4f, 30.0f) == 30.0f);
    }

    // 验证速度目标跨过零点时的斜坡
    TEST_CASE("Over-Center")
    {
        CHECK(limitVel(20000.0f, 1000.0f, 5.0E-4f, 30.0f) == 9.5f);
        CHECK(limitVel(20000.0f, -1000.0f, 5.0E-4f, 30.0f) == Approx(10.5f));
    }
}

TEST_SUITE("vel_ramp")
{
    // 速度斜坡原有，input_vel_ 表示输入速度，vel_setpoint_ 表示速度设定值
    // vel_ramp_rate 表示速度斜坡每秒允许的变化量
    float vel_ramp_old(float input_vel_, float vel_setpoint_, float vel_ramp_rate)
    {
        float max_step_size = 0.000125f * vel_ramp_rate; // 最大步进大小
        float full_step = input_vel_ - vel_setpoint_; // 全部步进
        float step; // 步进
        if (std::abs(full_step) > max_step_size) {
            step = std::copysignf(max_step_size, full_step);
        } else {
            step = full_step;
        }
        return step;
    }

    // 速度斜坡新，input_vel_ 表示输入速度，vel_setpoint_ 表示速度设定值
    // vel_ramp_rate 表示速度斜坡每秒允许的变化量
    float vel_ramp_new(float input_vel_, float vel_setpoint_, float vel_ramp_rate)
    {
        float max_step_size = 0.000125f * vel_ramp_rate; // 最大步进大小
        float full_step = input_vel_ - vel_setpoint_; // 全部步进
        return std::clamp(full_step, -max_step_size, max_step_size);
    }

    // 奇偶校验，v 表示用于计算奇偶校验的编码器数据字
    uint8_t parity(uint16_t v)
    {
        v ^= v >> 8;
        v ^= v >> 4;
        v ^= v >> 2;
        v ^= v >> 1;
        return v & 1;
    }

    // 比较两种计算实现的结果
    TEST_CASE("Equivalence")
    {
        float vel_setpoint = 0.0f; // 速度设定值
        float vel_ramp_rate = 8000; // 速度斜坡每秒允许的变化量
        float input_vel = 0.0f; // 输入速度
        CHECK(vel_ramp_old(input_vel, vel_setpoint, vel_ramp_rate) == vel_ramp_new(input_vel, vel_setpoint, vel_ramp_rate));

        input_vel = 10.0f;
        CHECK(vel_ramp_old(input_vel, vel_setpoint, vel_ramp_rate) == vel_ramp_new(input_vel, vel_setpoint, vel_ramp_rate));

        input_vel = 10000.0f;
        CHECK(vel_ramp_old(input_vel, vel_setpoint, vel_ramp_rate) == vel_ramp_new(input_vel, vel_setpoint, vel_ramp_rate));

        input_vel = -10000.0f;
        CHECK(vel_ramp_old(input_vel, vel_setpoint, vel_ramp_rate) == vel_ramp_new(input_vel, vel_setpoint, vel_ramp_rate));

        input_vel = -0.1234f;
        CHECK(vel_ramp_old(input_vel, vel_setpoint, vel_ramp_rate) == vel_ramp_new(input_vel, vel_setpoint, vel_ramp_rate));

        input_vel = 0.1234f;
        CHECK(vel_ramp_old(input_vel, vel_setpoint, vel_ramp_rate) == vel_ramp_new(input_vel, vel_setpoint, vel_ramp_rate));
    }

    // 比较奇偶校验实现对输入字的判定结果
    TEST_CASE("Parity")
    {
        CHECK(parity(0x0DDF & 0x7FFF) == 0);
        CHECK(parity(0x8DDF & 0x7FFF) == 0);
        CHECK(parity(0x5BFF & 0x7FFF) == 1);
    }
}

TEST_SUITE("")
{
    // 步进回调，step_dir_active_ 表示步进方向生效，dir_pin 表示方向引脚，input_pos_ 表示输入位置
    // turns_per_step 表示圈数每步进
    float step_cb(bool step_dir_active_, bool dir_pin, float &input_pos_, float turns_per_step)
    {
        if (step_dir_active_) {
            // const bool dir_pin = dir_gpio_.read();
            const float dir = dir_pin ? 1.0f : -1.0f; // 方向
            input_pos_ += dir * turns_per_step;
            // controller_.input_pos_ += dir * config_.turns_per_step;
            // controller_.input_pos_updated();
        }
        return input_pos_;
    }

    // 步进回调新，step_dir_active_ 表示步进方向生效，dir_pin 表示方向引脚，steps_ 表示步数
    // turns_per_step 表示圈数每步进
    float step_cb_new(bool step_dir_active_, bool dir_pin, int64_t &steps_, float turns_per_step)
    {
        if (step_dir_active_) {
            dir_pin ? ++steps_ : --steps_;
            // controller_.input_pos_ = steps_ * config_.turns_per_step;
            // controller_.input_pos_updated();
        }
        return steps_ * turns_per_step;
    }

    // 验证步进与方向输入如何更新轴位置
    TEST_CASE("step_cb")
    {
        bool step_dir_active = true; // 步进方向生效
        bool dir_pin = true; // 方向引脚
        float input_pos = 0.0f; // 输入位置
        float turns_per_step = 1 / 8192.0f; // 圈数每步进
        int64_t steps = 0; // 步数

        CHECK(step_cb(step_dir_active, dir_pin, input_pos, turns_per_step) == step_cb_new(step_dir_active, dir_pin, steps, turns_per_step));

        for (uint64_t i = 0; i < 1ULL << 33; ++i) {
            step_cb(step_dir_active, dir_pin, input_pos, turns_per_step);
            step_cb_new(step_dir_active, dir_pin, steps, turns_per_step);
        }

        std::cout << step_cb(step_dir_active, dir_pin, input_pos, turns_per_step) << '\n';
        std::cout << step_cb_new(step_dir_active, dir_pin, steps, turns_per_step) << '\n';
    }
}
