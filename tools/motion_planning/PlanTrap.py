# Copyright (c) 2018 Paul Guénette
# Copyright (c) 2018 Oskar Weigl

# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:

# The above copyright notice and this permission notice shall be included in all
# copies or substantial portions of the Software.

# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.

# This algorithm is based on:
# FIR filter-based online jerk-constrained trajectory generation
# https://www.researchgate.net/profile/Richard_Bearee/publication/304358769_FIR_filter-based_online_jerk-controlled_trajectory_generation/links/5770ccdd08ae10de639c0ff7/FIR-filter-based-online-jerk-controlled-trajectory-generation.pdf

import numpy as np
import math
import matplotlib.pyplot as plt
import random

# Symbol                     Description
# Ta, Tv and Td              Duration of the stages of the AL profile
# Xi and Vi                  Adapted initial conditions for the AL profile
# Xf                         Position set-point
# s                          Direction (sign) of the trajectory
# Vmax, Amax, Dmax and jmax  Kinematic bounds
# Ar, Dr and Vr              Reached values of acceleration and velocity

# Test scales:
# 位置范围
pos_range  = 10000.0
# 速度上限范围
Vmax_range = 8000.0
# 加速度上限范围
Amax_range = 10000.0
# 绘制范围
plot_range = 10000.0


# 初始化规划梯形轨迹实例，Xf 表示目标位置，Xi 表示起始位置，Vi 表示初速度，Vmax 表示速度上限，Amax 表示加速度上限
# Dmax 表示减速度幅值上限
def PlanTrap(Xf, Xi, Vi, Vmax, Amax, Dmax):
    # 起点到目标的位移
    dX = Xf - Xi    # Distance to travel
    # 从初速度制动至零所需的距离
    stop_dist = Vi**2 / (2*Dmax)  # Minimum stopping distance
    # 按初速度方向制动所需的位移
    dXstop = np.sign(Vi)*stop_dist # Minimum stopping displacement
    # 巡航速度的方向符号
    s = np.sign(dX - dXstop)   # Sign of coast velocity (if any)
    # 加速段采用的有符号加速度
    Ar = s*Amax     # Maximum Acceleration (signed)
    # 减速段采用的有符号加速度
    Dr = -s*Dmax    # Maximum Deceleration (signed)
    # 匀速段的有符号速度
    Vr = s*Vmax     # Maximum Velocity (signed)

    # If we start with a speed faster than cruising, then we need to decel instead of accel
    # aka "double deceleration move" in the paper
    if s*Vi > s*Vr:
        print("Handbrake!")
        Ar = -s*Amax

    # Time to accel/decel to/from Vr (cruise speed)
    # 加速段持续时间
    Ta = (Vr-Vi)/Ar
    # 减速段持续时间
    Td = -Vr/Dr

    # Integral of velocity ramps over the full accel and decel times to get
    # minimum displacement required to reach cuising speed
    # 达到巡航速度再制动所需的位移
    dXmin = Ta*(Vr+Vi)/2.0 + Td*(Vr)/2.0

    # Are we displacing enough to reach cruising speed?
    if s*dX < s*dXmin:
        print("Short Move:")
        # From paper:
        # Vr = s*math.sqrt((-(Vi**2/Ar)-2*dX)/(1/Dr-1/Ar))
        # Simplified for less divisions:
        Vr = s*math.sqrt((Dr*Vi**2 + 2*Ar*Dr*dX) / (Dr-Ar))
        Ta = max(0, (Vr - Vi)/Ar)
        Td = max(0, -Vr/Dr)
        # 匀速段持续时间
        Tv = 0
    else:
        print("Long move:")
        Tv = (dX - dXmin)/Vr # Coasting time

    # 轨迹总时长
    Tf = Ta+Tv+Td

    print("Xi: {:.2f}\tXf: {:.2f}\tVi: {:.2f}".format(Xi, Xf, Vi))
    print("Amax: {:.2f}\tVmax: {:.2f}\tDmax: {:.2f}".format(Amax, Vmax, Dmax))
    print("dX: {:.2f}\tdXst: {:.2f}\tdXmin: {:.2f}".format(dX, dXstop, dXmin))
    print("Ar: {:.2f}\tVr: {:.2f}\tDr: {:.2f}".format(Ar, Vr, Dr))
    print("Ta: {:.2f}\tTv: {:.2f}\tTd: {:.2f}".format(Ta, Tv, Td))

    return (Ar, Vr, Dr, Ta, Tv, Td, Tf)

# 初始化求值梯形轨迹实例，Xf 表示目标位置，Xi 表示起始位置，Vi 表示初速度，Ar 表示加速段采用的有符号加速度
# Vr 表示匀速段的有符号速度，Dr 表示减速段采用的有符号加速度，Ta 表示加速段持续时间，Tv 表示匀速段持续时间
# Td 表示减速段持续时间，Tf 表示轨迹总时长
def EvalTrap(Xf, Xi, Vi, Ar, Vr, Dr, Ta, Tv, Td, Tf):
    # Create the time series and preallocate the position, velocity, and acceleration arrays
    # t轨迹
    t_traj = np.arange(0, Tf+0.1, 1/10000)
    # 初值为 [None]*len(t_traj)
    y = [None]*len(t_traj)
    # 规划速度
    yd = [None]*len(t_traj)
    # 规划加速度
    ydd = [None]*len(t_traj)

    # We only know acceleration (Ar and Dr), so we integrate to create
    # the velocity and position curves
    # y加速度
    y_Accel = Xi + Vi*Ta + 0.5*Ar*Ta**2

    # 当前迭代的索引
    for i in range(len(t_traj)):
        # 相对轨迹起点的时间
        t = t_traj[i]
        if t < 0: # Initial conditions
            y[i]   = Xi
            yd[i]  = Vi
            ydd[i] = 0
        elif t < Ta: # Acceleration
            y[i]   = Xi + Vi*t + 0.5*Ar*t**2
            yd[i]  = Vi + Ar*t
            ydd[i] = Ar
        elif t < Ta+Tv: # Coasting
            y[i]   = y_Accel + Vr*(t-Ta)
            yd[i]  = Vr
            ydd[i] = 0
        elif t < Tf: # Deceleration
            # 相对轨迹终点的时间
            td     = t-Tf
            y[i]   = Xf + 0*td + 0.5*Dr*td**2
            yd[i]  = 0 + Dr*td
            ydd[i] = Dr
        elif t >= Tf: # Final condition
            y[i]   = Xf
            yd[i]  = 0
            ydd[i] = 0
        else:
            raise ValueError("t = {} is outside of considered range".format(t))
        
    # 状态增量
    dy = np.diff(y)
    # 状态增量最大
    dy_max = np.max(np.abs(dy))
    # 取自 np.diff(yd)
    dyd = np.diff(yd)
    # dyd最大
    dyd_max = np.max(np.abs(dyd))
    print("dy_max: {:.2f}\tdyd_max: {:.2f}".format(dy_max, dyd_max))

    # 错误
    error = False
    if dy_max/pos_range > 0.001:
        print("---------- Bad Pos Continuity --------------------")
        error = True
    if dyd_max/Vmax_range > 0.001:
        print("---------- Bad Vel Continuity --------------------")
        error = True
    if abs(Xi-y[0]) > 0.0001:
        print("---------- Bad Initial Position --------------------")
        error = True
    if abs(Xf-y[-1]) > 0.0001:
        print("---------- Bad Final Position --------------------")
        error = True
    if abs(Vi-yd[0]) > 0.0001:
        print("---------- Bad Initial Velocity --------------------")
        error = True
    if abs(yd[-1]) > 0.0001:
        print("---------- Bad Final Velocity --------------------")
        error = True

    if error:
        import ipdb; ipdb.set_trace()

    return (y, yd, ydd, t_traj)

# 图形测试
def graphical_test():
    # 编号行数
    numRows = 3
    # 编号列数
    numCols = 5
    # fig 为Matplotlib图形对象，axes 表示各轴
    fig, axes = plt.subplots(numRows, numCols)
    random.seed(3) # Repeatable tests by using specific seed
    # 当前测试或绘图迭代序号
    for x in range(numRows*numCols):
        # 当前行
        rownow = int(x/numCols)
        # 当前列
        colnow = x % numCols
        print("row: {}, col: {}".format(rownow, colnow))

        # 速度上限
        Vmax = random.uniform(0.1*Vmax_range, Vmax_range)
        # 加速度上限
        Amax = random.uniform(0.1*Amax_range, Amax_range)
        # 减速度幅值上限
        Dmax = Amax
        # 目标位置
        Xf = random.uniform(-pos_range, pos_range)
        # 起始位置
        Xi = random.uniform(-pos_range, pos_range)
        if random.random() <= 0.5:
            # 初速度
            Vi = random.uniform(-Vmax*1.5, Vmax*1.5)
        else:
            Vi = 0

        # Ar 表示加速段采用的有符号加速度，Vr 表示匀速段的有符号速度，Dr 表示减速段采用的有符号加速度，Ta 表示加速段持续时间
        # Tv 表示匀速段持续时间，Td 表示减速段持续时间，Tf 表示轨迹总时长
        (Ar, Vr, Dr, Ta, Tv, Td, Tf) = PlanTrap(Xf, Xi, Vi, Vmax, Amax, Dmax)
        # Y 表示规划位置，Yd 表示规划轨迹的瞬时速度，Ydd 表示规划轨迹的瞬时加速度，t 表示相对轨迹起点的时间
        (Y, Yd, Ydd, t) = EvalTrap(Xf, Xi, Vi, Ar, Vr, Dr, Ta, Tv, Td, Tf)

        # Plotting
        # 主绘图坐标轴
        ax1 = axes[rownow, colnow]
        # Vel limits (draw first for clearer z-order)
        ax1.plot([t[0], t[-1]], [Vmax, Vmax], 'g--')
        ax1.plot([t[0], t[-1]], [-Vmax, -Vmax], 'g--')

        ax1.plot(t, Y) # Pos
        ax1.plot(t, Yd) # Vel
        ax1.plot(0, Xi, 'bo') # Pos Initial
        ax1.plot(0, Vi, 'ro') # Vel Initial
        ## TODO: pull out Ta+Td+Td from planner for correct plot points
        ax1.plot(t[-1]-0.1, Xf, 'b*') # Pos Final
        ax1.plot(t[-1]-0.1, 0, 'r*') # Vel Final

        ax1.set_ylim(-plot_range, plot_range)

        print()

    plt.show()

# 大测试
def large_test():
    random.seed(1) # Repeatable tests by using specific seed
    # 当前测试或绘图迭代序号
    for x in range(100):
        print("Test {}".format(x))
        # 速度上限
        Vmax = random.uniform(0.1*Vmax_range, Vmax_range)
        # 加速度上限
        Amax = random.uniform(0.1*Amax_range, Amax_range)
        # 减速度幅值上限
        Dmax = Amax
        # 目标位置
        Xf = random.uniform(-pos_range, pos_range)
        # 起始位置
        Xi = random.uniform(-pos_range, pos_range)
        if random.random() <= 0.5:
            # 初速度
            Vi = random.uniform(-Vmax*1.5, Vmax*1.5)
        else:
            Vi = 0

        # Ar 表示加速段采用的有符号加速度，Vr 表示匀速段的有符号速度，Dr 表示减速段采用的有符号加速度，Ta 表示加速段持续时间
        # Tv 表示匀速段持续时间，Td 表示减速段持续时间，Tf 表示轨迹总时长
        (Ar, Vr, Dr, Ta, Tv, Td, Tf) = PlanTrap(Xf, Xi, Vi, Vmax, Amax, Dmax)
        # Y 表示规划位置，Yd 表示规划轨迹的瞬时速度，Ydd 表示规划轨迹的瞬时加速度，t 表示相对轨迹起点的时间
        (Y, Yd, Ydd, t) = EvalTrap(Xf, Xi, Vi, Ar, Vr, Dr, Ta, Tv, Td, Tf)

        print()

if __name__ == '__main__':
    large_test()
    graphical_test()