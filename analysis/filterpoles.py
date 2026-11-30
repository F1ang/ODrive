
import numpy as np
import sympy as sp
from scipy.integrate import solve_ivp
import matplotlib.pyplot as plt

# ------------------------------ 仿真两种二阶控制系统的动态响应 ----------------------------- #

# 是否仿真质量弹簧模型
do_mass_spring = True
# 是否仿真锁相环
do_PLL = False

# 带宽
bandwidth = 10

# 位置参考
pos_ref = 0
# 速度参考
vel_ref = 0
# 初始位置
init_pos = 1000
# 初始速度
init_vel = 0

# 绘图结束时间
plotend = 1
# 绘图采样频率
plotfrequency = 1000.0

# fig 为Matplotlib图形对象，ax1 表示主绘图坐标轴
fig, ax1 = plt.subplots()

if do_mass_spring:
    # 2nd order system response with manipulation of velocity only
    # This is similar to a mass/spring/damper system
    # pos_dot = vel
    # vel_dot = Kp * delta_pos + Ki * delta_vel

    # 积分增益
    Ki = 2.0 * bandwidth
    # 比例增益
    Kp = 0.25 * Ki**2

    # 计算给定状态的位置和速度导数，t 表示求解器当前时刻，X 表示由位置与速度构成的状态向量
    def get_Xdot(t, X):
        # 位置
        pos = X[0]
        # 速度
        vel = X[1]

        # 目标位置与估算位置之差
        pos_err = pos_ref - pos
        # 速度误差
        vel_err = vel_ref - vel
        
        # 位置导数
        pos_dot = vel
        # 速度导数
        vel_dot = Kp * pos_err + Ki * vel_err

        # 位置和速度对时间的导数
        Xdot = [pos_dot, vel_dot]
        return Xdot

    # 常微分方程求解结果
    sol = solve_ivp(get_Xdot, (0.0, plotend), [init_pos, init_vel], t_eval=np.linspace(0, plotend, plotend*plotfrequency))

    # 颜色
    color = 'tab:red'
    ax1.set_xlabel('time (s)')
    ax1.set_ylabel('pos', color=color)
    ax1.plot(np.transpose(sol.t), np.transpose(sol.y[0,:]), label='physical mass', color=color)
    ax1.tick_params(axis='y', labelcolor=color)

    # 共用横轴的第二个坐标轴
    ax2 = ax1.twinx()  # instantiate a second axes that shares the same x-axis

    color = 'tab:blue'
    ax2.set_ylabel('vel', color=color)  # we already handled the x-label with ax1
    ax2.plot(np.transpose(sol.t), np.transpose(sol.y[1,:]), label='physical mass', color=color)
    ax2.tick_params(axis='y', labelcolor=color)


if do_PLL:
    # 2nd order system response with a "slipping displacement" term directly on position
    # This formulation is given in the sensorless PLL paper
    # pos_dot = vel + Kp * delta_pos
    # vel_dot = Ki * delta_pos

    Kp = 2.0 * bandwidth
    Ki = 0.25 * Kp**2

    # 计算给定状态的位置和速度导数，t 表示求解器当前时刻，X 表示由位置与速度构成的状态向量
    def get_Xdot(t, X):
        # 位置
        pos = X[0]
        # 速度
        vel = X[1]

        # 目标位置与估算位置之差
        pos_err = pos_ref - pos
        # 速度误差
        vel_err = vel_ref - vel

        # 位置导数
        pos_dot = vel + Kp * pos_err
        # 速度导数
        vel_dot = Ki * pos_err

        # 位置和速度对时间的导数
        Xdot = [pos_dot, vel_dot]
        return Xdot

    sol = solve_ivp(get_Xdot, (0.0, plotend), [init_pos, init_vel], t_eval=np.linspace(0, plotend, plotend*plotfrequency))

    plt.plot(np.transpose(sol.t), np.transpose(sol.y[0,:]), label='PLL pos')
    plt.plot(np.transpose(sol.t), np.transpose(sol.y[1,:]), label='PLL vel')



plt.legend()
plt.show(block=True)