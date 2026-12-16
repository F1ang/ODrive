
#include <doctest.h>
#include <limits.h>
#include <cmath>
#include <iostream>
#include <random>

#include "MotorControl/utils.hpp"

// TODO: This is currently a copy-paste of the real code due to non-trivial
// include dependencies. Should include real code.

class TrapezoidalTrajectory
{
public:
    struct Step_t {
        float Y; // 规划位置
        float Yd; // 规划轨迹的瞬时速度
        float Ydd; // 规划轨迹的瞬时加速度
    };

    explicit TrapezoidalTrajectory(); // 梯形轨迹轨迹
    // 根据起止位置、初速度和运动约束规划轨迹，Xf 表示目标位置，Xi 表示起始位置，Vi 表示初速度
    bool planTrapezoidal(float Xf, float Xi, float Vi,
                         // Vmax 表示速度上限，Amax 表示加速度上限，Dmax 表示减速度幅值上限
                         float Vmax, float Amax, float Dmax);
    Step_t eval(float t); // 按经过时间计算轨迹的位置、速度和加速度，t 表示相对轨迹起点的时间

    float Xi_; // 起始位置
    float Xf_; // 目标位置
    float Vi_; // 初速度

    float Ar_; // 加速段采用的有符号加速度
    float Vr_; // 匀速段的有符号速度
    float Dr_; // 减速段采用的有符号加速度

    float Ta_; // 加速段持续时间
    float Tv_; // 匀速段持续时间
    float Td_; // 减速段持续时间
    float Tf_; // 轨迹总时长

    float yAccel_; // 加速段终点的位置

    float t_; // 相对轨迹起点的时间
};

// A sign function where input 0 has positive sign (not 0)
// 返回符号，零按正向处理，val 表示数值
float sign_hard(float val)
{
    return (std::signbit(val)) ? -1.0f : 1.0f;
}

// Symbol                     Description
// Ta, Tv and Td              Duration of the stages of the AL profile
// Xi and Vi                  Adapted initial conditions for the AL profile
// Xf                         Position set-point
// s                          Direction (sign) of the trajectory
// Vmax, Amax, Dmax and jmax  Kinematic bounds
// Ar, Dr and Vr              Reached values of acceleration and velocity

// 梯形轨迹轨迹
TrapezoidalTrajectory::TrapezoidalTrajectory() {}

// 根据起止位置、初速度和运动约束规划轨迹，Xf 表示目标位置，Xi 表示起始位置，Vi 表示初速度
bool TrapezoidalTrajectory::planTrapezoidal(float Xf, float Xi, float Vi,
                                            // Vmax 表示速度上限，Amax 表示加速度上限，Dmax 表示减速度幅值上限
                                            float Vmax, float Amax, float Dmax)
{
    float dX = Xf - Xi; // 起点到目标的位移 | Distance to travel
    float stop_dist = (Vi * Vi) / (2.0f * Dmax); // 从初速度制动至零所需的距离 | Minimum stopping distance
    float dXstop = std::copysign(stop_dist, Vi); // 按初速度方向制动所需的位移 | Minimum stopping displacement
    float s = sign_hard(dX - dXstop); // 巡航速度的方向符号 | Sign of coast velocity (if any)
    Ar_ = s * Amax; // Maximum Acceleration (signed)
    Dr_ = -s * Dmax; // Maximum Deceleration (signed)
    Vr_ = s * Vmax; // Maximum Velocity (signed)

    // If we start with a speed faster than cruising, then we need to decel instead of accel
    // aka "double deceleration move" in the paper
    if ((s * Vi) > (s * Vr_)) {
        Ar_ = -s * Amax;
    }

    // Time to accel/decel to/from Vr (cruise speed)
    Ta_ = (Vr_ - Vi) / Ar_;
    Td_ = -Vr_ / Dr_;

    // Integral of velocity ramps over the full accel and decel times to get
    // minimum displacement required to reach cuising speed
    float dXmin = 0.5f * Ta_ * (Vr_ + Vi) + 0.5f * Td_ * Vr_; // 达到巡航速度再制动所需的位移

    // Are we displacing enough to reach cruising speed?
    if (s * dX < s * dXmin) {
        // Short move (triangle profile)
        Vr_ = s * std::sqrt(std::max((Dr_ * SQ(Vi) + 2 * Ar_ * Dr_ * dX) / (Dr_ - Ar_), 0.0f));
        // Vr_ = s * std::sqrt((Dr_*SQ(Vi) + 2*Ar_*Dr_*dX) / (Dr_ - Ar_));
        Ta_ = std::max(0.0f, (Vr_ - Vi) / Ar_);
        Td_ = std::max(0.0f, -Vr_ / Dr_);
        Tv_ = 0.0f;
    } else {
        // Long move (trapezoidal profile)
        Tv_ = (dX - dXmin) / Vr_;
    }

    // Fill in the rest of the values used at evaluation-time
    Tf_ = Ta_ + Tv_ + Td_;
    Xi_ = Xi;
    Xf_ = Xf;
    Vi_ = Vi;
    yAccel_ = Xi + Vi * Ta_ + 0.5f * Ar_ * SQ(Ta_); // pos at end of accel phase

    return true;
}

// 按经过时间计算轨迹的位置、速度和加速度，t 表示相对轨迹起点的时间
TrapezoidalTrajectory::Step_t TrapezoidalTrajectory::eval(float t)
{
    Step_t trajStep; // 当前时刻对应的轨迹状态
    if (t < 0.0f) { // Initial Condition
        trajStep.Y = Xi_;
        trajStep.Yd = Vi_;
        trajStep.Ydd = 0.0f;
    } else if (t < Ta_) { // Accelerating
        trajStep.Y = Xi_ + Vi_ * t + 0.5f * Ar_ * SQ(t);
        trajStep.Yd = Vi_ + Ar_ * t;
        trajStep.Ydd = Ar_;
    } else if (t < Ta_ + Tv_) { // Coasting
        trajStep.Y = yAccel_ + Vr_ * (t - Ta_);
        trajStep.Yd = Vr_;
        trajStep.Ydd = 0.0f;
    } else if (t < Tf_) { // Deceleration
        float td = t - Tf_; // 相对轨迹终点的时间
        trajStep.Y = Xf_ + 0.5f * Dr_ * SQ(td);
        trajStep.Yd = Dr_ * td;
        trajStep.Ydd = Dr_;
    } else if (t >= Tf_) { // Final Condition
        trajStep.Y = Xf_;
        trajStep.Yd = 0.0f;
        trajStep.Ydd = 0.0f;
    } else {
        // TODO: report error here
    }

    return trajStep;
}

static_assert(sizeof(float) * CHAR_BIT == 32);

// 运行轨迹测试，goal 表示目标，position 表示位置，velocity 表示速度，Vmax 表示速度上限
// Amax 表示加速度上限，Dmax 表示减速度幅值上限
void run_trajectory_test(float goal, float position, float velocity, float Vmax, float Amax, float Dmax)
{
    float dt = 0.000125f; // 时间步长
    int replan_interval = 10; // 重新规划间隔 | must be > 2 (see note below)
    float t = 0.0f; // 相对轨迹起点的时间
    float Vmax_test = std::max(Vmax, std::abs(velocity)); // 速度上限测试

    TrapezoidalTrajectory traj{}; // 轨迹

    int replan_counter = 0; // 重新规划计数器

    do {
        if (replan_counter <= 0) {
            CHECK(traj.planTrapezoidal(goal, position, velocity, Vmax, Amax, Dmax));
            t = 0.0f;
            replan_counter = replan_interval;
        } else {
            replan_counter--;
        }

        TrapezoidalTrajectory::Step_t step = traj.eval(t); // 步进
        t += dt;

        // std::cerr << "vel: " << step.Yd << ", pos: " << step.Y << "\n";

        // Check if acceleration within bounds
        if (velocity >= 0.0f) {
            CHECK(step.Ydd <= Amax);
            CHECK(step.Ydd >= -Dmax);
            CHECK((step.Yd - velocity) / dt <= Amax * 1.002f);
            CHECK((step.Yd - velocity) / dt >= -Dmax * 1.002f);
        } else {
            CHECK(step.Ydd <= Dmax);
            CHECK(step.Ydd >= -Amax);
            CHECK((step.Yd - velocity) / dt <= Dmax * 1.002f);
            CHECK((step.Yd - velocity) / dt >= -Amax * 1.002f);
        }

        // Check if velocity within bounds
        CHECK(step.Yd >= -Vmax_test);
        CHECK(step.Yd <= Vmax_test);
        CHECK((step.Y - position) / dt >= -Vmax_test * 1.002f);
        CHECK((step.Y - position) / dt <= Vmax_test * 1.002f);
        velocity = step.Yd;

        // Check if position is making progress
        // TODO: the trajectory planner currently needs three "warm-up" iterations
        // until its position makes progress. This should probably be revisited.
        // TODO: this is disabled currently because there are legitimate trajectories
        // where the position first moves in the wrong direction.
        // if ((replan_counter < replan_interval - 2) && (t <= traj.Tf_)) {
        //    CHECK(std::abs(step.Y - goal) < std::abs(position - goal));
        //}
        position = step.Y;

    } while (t <= traj.Tf_);

    CHECK(position >= goal - 1.0f);
    CHECK(position <= goal + 1.0f);
    CHECK(velocity >= -Dmax * dt);
    CHECK(velocity <= Dmax * dt);
}

TEST_SUITE("Trajectory Planner")
{
    // these form a triangle trajectory because 2*v^2/(2*a) = 2 * 27712^2 / (2*22288) = 34456 > 16384
    // 验证负向短行程生成三角速度曲线
    TEST_CASE("neg-dir-triangle")
    {
        run_trajectory_test(-8192.0f, 8192.0f, 0.0f, 27712.0f, 22288.0f, 22288.0f);
    }
    // 验证正向短行程生成三角速度曲线
    TEST_CASE("pos-dir-triangle")
    {
        run_trajectory_test(8192.0f, -8192.0f, 0.0f, 27712.0f, 22288.0f, 22288.0f);
    }

    // these form a trapezoid trajectory because 2*v^2/(2*a) = 2 * 27712^2 / (2*22288) = 34456 < 16384
    // 验证负向长行程生成含匀速段的梯形速度曲线
    TEST_CASE("neg-dir-trapezoid")
    {
        run_trajectory_test(-25000.0f, 25000.0f, 0.0f, 27712.0f, 22288.0f, 22288.0f);
    }
    // 验证正向长行程生成含匀速段的梯形速度曲线
    TEST_CASE("pos-dir-trapezoid")
    {
        run_trajectory_test(25000.0f, -25000.0f, 0.0f, 27712.0f, 22288.0f, 22288.0f);
    }

    // for the following tests note that v^2/(2*a) = 27712^2 / (2*22288) = 17227 > 16384
    // 验证负向运动在直接制动距离不足时仍能抵达目标
    TEST_CASE("neg-dir-not-enough-braking-distance")
    {
        run_trajectory_test(-8192.0f, 8192.0f, -27712.0f, 27712.0f, 22288.0f, 22288.0f);
    }
    // 验证正向运动在直接制动距离不足时仍能抵达目标
    TEST_CASE("pos-dir-not-enough-braking-distance")
    {
        run_trajectory_test(8192.0f, -8192.0f, 27712.0f, 27712.0f, 22288.0f, 22288.0f);
    }

    // 验证负向初速度超限时的规划结果
    TEST_CASE("neg-dir-over-speed")
    {
        run_trajectory_test(-8192.0f, 8192.0f, -40000.0f, 27712.0f, 22288.0f, 22288.0f);
    }
    // 验证正向初速度超限时的规划结果
    TEST_CASE("pos-dir-over-speed")
    {
        run_trajectory_test(8192.0f, -8192.0f, 40000.0f, 27712.0f, 22288.0f, 22288.0f);
    }
}
