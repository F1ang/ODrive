#include <cmath>
#include "odrive_main.h"
#include "utils.hpp"

// A sign function where input 0 has positive sign (not 0)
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
// 位置、速度、加速度=>规划轨迹 Xf 目标位置，Xi 当前位置，Vi 当前速度
bool TrapezoidalTrajectory::planTrapezoidal(float Xf, float Xi, float Vi,
                                            // Vmax 表示速度上限，Amax 表示加速度上限，Dmax 表示减速度幅值上限
                                            float Vmax, float Amax, float Dmax)
{
    float dX = Xf - Xi;
    float stop_dist = (Vi * Vi) / (2.0f * Dmax); // 制动的距离
    float dXstop = std::copysign(stop_dist, Vi);
    float s = sign_hard(dX - dXstop);
    Ar_ = s * Amax;
    Dr_ = -s * Dmax;
    Vr_ = s * Vmax;

    // If we start with a speed faster than cruising, then we need to decel instead of accel
    // aka "double deceleration move" in the paper
    if ((s * Vi) > (s * Vr_)) { // 超速
        Ar_ = -s * Amax;
    }

    // Time to accel/decel to/from Vr (cruise speed)
    Ta_ = (Vr_ - Vi) / Ar_; // 加速与减速时间
    Td_ = -Vr_ / Dr_;

    // Integral of velocity ramps over the full accel and decel times to get
    // minimum displacement required to reach cuising speed
    float dXmin = 0.5f * Ta_ * (Vr_ + Vi) + 0.5f * Td_ * Vr_; // 达到巡航速度所需的最小位移(加速位移+减速位移)

    // Are we displacing enough to reach cruising speed?
    if (s * dX < s * dXmin) { // 三角形轨迹
        // Short move (triangle profile)
        Vr_ = s * std::sqrt(std::max((Dr_ * SQ(Vi) + 2 * Ar_ * Dr_ * dX) / (Dr_ - Ar_), 0.0f)); // 加速位移+减速位移=>实际规划巡航速度
        Ta_ = std::max(0.0f, (Vr_ - Vi) / Ar_);
        Td_ = std::max(0.0f, -Vr_ / Dr_);
        Tv_ = 0.0f;
    } else { // 梯形轨迹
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

// 轨迹运动规划值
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