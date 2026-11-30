import os
import matplotlib.pyplot as plt
from control.matlab import *
import numpy as np


# Input: Current (A)
# Output: Torque (Nm)
# Params: Kt (Nm/A)
# 构造电流到转矩的传递函数，Kt 表示转矩常数
def motor(Kt):
    return tf(Kt, 1)

# Mass-Spring-Damper
# Input: Force
# Output: Position
# Params:   m (kg)
#           b 
#           k (N/m)
# 构造外力到位移的状态空间模型，m 表示质量，b 表示黏性阻尼系数，k 表示弹簧刚度
def mass(m, b, k):
    # 质量弹簧阻尼系统的状态矩阵
    A = [[0, 1.], [-k/m, -b/m]]
    # 外力对应的输入矩阵
    B = [[0], [1/m]]
    # 选取位移输出的观测矩阵
    C = [[1., 0]]
    return ss(A, B, C, 0)

# Input: Torque (Nm)
# Output: Force (N)
# Params: r (m)
# 构造转矩到切向力的传递函数，r 表示滑轮半径
def pulley(r):
    return tf(r, 1)

# Make s a transfer function s/1
# 拉普拉斯算子
s = tf('s')
print(s)

# build a new transfer function using our variable s as a handy placeholder
# 连续时间传递函数模型
sys = 1 / (s*s + s + 1)
print(sys)

# Hit the system with a step command
# yout 表示输出状态，T 表示阶跃响应的采样时刻
yout, T = step(sys)
plt.plot(T, yout)

# convert our continuous time model to discrete time via Tustin at 0.01s timestep
# 离散时间模型
sysd = c2d(tf(sys), 0.01, method='tustin')
print(sysd)

# Hit the discrete system with a step command, and sample it at 0.01 timestep from 0 to 14 seconds
yout, T = step(sysd, np.arange(0, 14, 0.01))
plt.plot(T, yout)
plt.legend(['Continuous', 'Discrete'])

# Build a system based on the series connection of the motor, pulley, and mass "blocks"
sys = series(motor(2.5), pulley(0.015), mass(0.10, .1, .1))
print(tf(sys))

# Step our series system, returning y (outputs) and x (states)
# 状态轨迹
yout, T, xout = step(sys, return_x=True)
plt.figure()
plt.plot(T, yout)
plt.plot(T, xout)
plt.legend(['Displacement', r'$x$', r'$\dot{x}$'])
plt.show()