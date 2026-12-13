#ifndef _TRAP_TRAJ_H
#define _TRAP_TRAJ_H

class TrapezoidalTrajectory {
public:
    struct Config_t {
        float vel_limit = 2.0f; // 速度上限 [turn/s]
        float accel_limit = 0.5f; // 加速度限值 [turn/s^2]
        float decel_limit = 0.5f; // 减速度限值 [turn/s^2]
    };
    
    struct Step_t {
        float Y; // 规划位置
        float Yd; // 规划轨迹的瞬时速度
        float Ydd; // 规划轨迹的瞬时加速度
    };

    // 根据起止位置、初速度和运动约束规划轨迹，Xf 表示目标位置，Xi 表示起始位置，Vi 表示初速度
    bool planTrapezoidal(float Xf, float Xi, float Vi,
                         // Vmax 表示速度上限，Amax 表示加速度上限，Dmax 表示减速度幅值上限
                         float Vmax, float Amax, float Dmax);
    Step_t eval(float t); // 按经过时间计算轨迹的位置、速度和加速度，t 表示相对轨迹起点的时间

    Axis* axis_ = nullptr; // 轴 | set by Axis constructor
    Config_t config_; // 配置

    float Xi_; // 起始位置
    float Xf_; // 目标位置
    float Vi_; // 初速度

    float Ar_; // 第一阶段加速度（带方向）
    float Vr_; // 实际规划巡航速度
    float Dr_; // 最终减速阶段加速度（带方向）

    float Ta_; // 加速段持续时间
    float Tv_; // 匀速段持续时间
    float Td_; // 减速段持续时间
    float Tf_; // 轨迹总时长

    float yAccel_; // 加速段终点的位置

    float t_; // 相对轨迹起点的时间
};

#endif