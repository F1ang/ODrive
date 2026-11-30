# this file is for the simulation of a 3-phase synchronous motor

import numpy as np
import scipy as sp
import scipy.signal as signal
import scipy.integrate
import matplotlib.pyplot as plt
import time

# ---------------------------------- 数学模型仿真 ---------------------------------- #

# 返回输入的符号，num 表示编号
def sign(num):
    if num > 0:
        return 1
    elif num < 0:
        return -1
    else:
        return 0

# 各积分级在一个时间步内的位置
C = np.array([0, 1/5, 3/10, 4/5, 8/9, 1])
# 各级斜率在中间状态中的权重矩阵
A = np.array([
    [0, 0, 0, 0, 0],
    [1/5, 0, 0, 0, 0],
    [3/40, 9/40, 0, 0, 0],
    [44/45, -56/15, 32/9, 0, 0],
    [19372/6561, -25360/2187, 64448/6561, -212/729, 0],
    [9017/3168, -355/33, 46732/5247, 49/176, -5103/18656]
])
# 合成步末状态的斜率权重
B = np.array([35/384, 0, 500/1113, 125/192, -2187/6784, 11/84])

# rk_step from scipy.integrate rk.py
# 用显式Runge–Kutta系数推进一个积分步，fun 表示计算状态导数的函数，t 表示仿真时间，y 表示当前状态向量
# f 表示当前步起点的状态导数，h 表示积分步长，A 表示各级斜率在中间状态中的权重矩阵，B 表示合成步末状态的斜率权重
# C 表示各积分级在一个时间步内的位置，K 表示保存各级状态导数的工作数组
def rk_step(fun, t, y, f, h, A, B, C, K):
    """Perform a single Runge-Kutta step.
    This function computes a prediction of an explicit Runge-Kutta method and
    also estimates the error of a less accurate method.
    Notation for Butcher tableau is as in [1]_.
    Parameters
    ----------
    fun : callable
        Right-hand side of the system.
    t : float
        Current time.
    y : ndarray, shape (n,)
        Current state.
    f : ndarray, shape (n,)
        Current value of the derivative, i.e., ``fun(x, y)``.
    h : float
        Step to use.
    A : ndarray, shape (n_stages, n_stages)
        Coefficients for combining previous RK stages to compute the next
        stage. For explicit methods the coefficients at and above the main
        diagonal are zeros.
    B : ndarray, shape (n_stages,)
        Coefficients for combining RK stages for computing the final
        prediction.
    C : ndarray, shape (n_stages,)
        Coefficients for incrementing time for consecutive RK stages.
        The value for the first stage is always zero.
    K : ndarray, shape (n_stages + 1, n)
        Storage array for putting RK stages here. Stages are stored in rows.
        The last row is a linear combination of the previous rows with
        coefficients
    Returns
    -------
    y_new : ndarray, shape (n,)
        Solution at t + h computed with a higher accuracy.
    f_new : ndarray, shape (n,)
        Derivative ``fun(t + h, y_new)``.
    References
    ----------
    .. [1] E. Hairer, S. P. Norsett G. Wanner, "Solving Ordinary Differential
           Equations I: Nonstiff Problems", Sec. II.4.
    """
    K[0] = f
    # s 表示积分级编号，a 表示当前积分级使用的斜率系数，c 表示当前积分级的时间系数
    for s, (a, c) in enumerate(zip(A[1:], C[1:]), start=1):
        # 状态增量
        dy = np.dot(K[:s].T, a[:s]) * h
        K[s] = fun(t + c * h, y + dy)

    # y新
    y_new = y + h * np.dot(K[:-1].T, B)
    # f新
    f_new = fun(t + h, y_new)

    K[-1] = f_new

    return y_new, f_new


# example params for d5065 motor
# phase_R = 0.039 Ohms
# phase_L = 0.0000157 H
# pole_pairs = 7
# KV = 270
# J = 1e-4
# b_coulomb = 0.001
# b_viscous = 0.001

class motor_pmsm_mechanical:
    # 初始化实例，J 表示转动惯量，b_coulomb 表示库仑摩擦转矩，b_viscous 表示黏性摩擦系数
    def __init__(self, J, b_coulomb, b_viscous):
        # J is moment of inertia
        # b_coulomb is coulomb friction coefficient
        # b_viscous is viscous friction coefficient
        # 转动惯量
        self.J = J
        # 库仑摩擦转矩
        self.b_c = b_coulomb
        # 黏性摩擦系数
        self.b_v = b_viscous

    # 计算当前状态的时间导数，t 表示仿真时间，y 表示当前状态向量，torque 表示转矩
    def diff_eqs(self, t, y, torque):
        # 机械角位置
        theta = y[0]
        # 机械角速度
        theta_dot = y[1]

        # 机械角加速度
        theta_ddot = (1/self.J) * (torque - self.b_v * theta_dot - self.b_c * sign(theta_dot))

        return np.array([theta_dot, theta_ddot])

# 预留的逆变器电压模型接口，vbus 表示母线电压，timings 表示定时值，
def inverter(vbus, timings, current):
    # this function should take the relevant inputs and output voltages in dq reference frame.
    pass

class motor:
    # 初始化实例，J 表示转动惯量，b_coulomb 表示库仑摩擦转矩，b_viscous 表示黏性摩擦系数，R 表示定子相电阻
    # L_q 为q轴电感，L_d 为d轴电感，KV 表示转速常数，pole_pairs 表示电机极对数，dT 表示仿真时间步长
    def __init__(self, J, b_coulomb, b_viscous, R, L_q, L_d, KV, pole_pairs, dT):
        # 仿真时间步长
        self.dT = dT
        # 库仑摩擦转矩
        self.b_coulomb = b_coulomb
        # 黏性摩擦系数
        self.b_viscous = b_viscous
        # 转速常数
        self.KV = KV
        # 电机极对数
        self.pole_pairs = pole_pairs
        # 转矩常数
        kt = 8.27/KV
        # 永磁体磁链
        self.lambda_m = 2*kt/(3*pole_pairs) #speed constant in Vs/rad (electrical rad)
        # 定子相电阻
        self.R = R
        # q轴电感
        self.L_q = L_q
        # d轴电感
        self.L_d = L_d
        # 转动惯量
        self.J = J

        # state variables for motor
        # 机械角位置
        self.theta = 0      # mechanical!
        # 机械角速度
        self.theta_dot = 0  # mechanical!
        # d轴电流
        self.I_d = 0
        # q轴电流
        self.I_q = 0

        # K matrix. For integrator?
        # np.empty((self.n_stages + 1, self.n_stages), dtype=self.y.dtype)
        # 保存各级状态导数的工作数组
        self.K = np.empty((7, 4))

    # 按给定时间序列积分并记录位置、速度和电流，t 表示仿真时间，u 表示依次为负载转矩、d轴电压和q轴电压的输入向量
    # x0 表示初始机械位置、角速度和dq轴电流
    def simulate(self, t, u, x0):
        # t is timesteps [t0, t1, ...]
        # u is [T_load, V_d, V_q]
        # x0 is initial states, [theta, theta_dot, I_d, I_q]
        # theta 表示机械角位置，theta_dot 表示机械角速度
        (self.theta, self.theta_dot, self.I_d, self.I_q) = x0
        # 时间
        time = []
        # 位置
        pos = []
        # 速度
        vel = []
        # d轴电流
        I_d = []
        # q轴电流
        I_q = []
        # 当前迭代的索引
        for i in range(len(t)):
            self.single_step_rk(u[2],u[1],u[0])
            time.append(i*self.dT)
            pos.append(self.theta)
            vel.append(self.theta_dot)
            I_d.append(self.I_d)
            I_q.append(self.I_q)

        return [time,pos,vel,I_d,I_q]

    # 保存下一积分步所用的电压与负载转矩，V_q 为q轴电压，V_d 为d轴电压，T_load 表示负载转矩
    def inputs(self, V_q, V_d, T_load):
        # q轴电压
        self.V_q = V_q
        # d轴电压
        self.V_d = V_d
        # 负载转矩
        self.T_load = T_load

    # 计算当前状态的时间导数，t 表示仿真时间，y 表示当前状态向量
    def diff_eqs(self, t, y):
        # inputs are self.V_q, self.V_d, self.T_load
        # state is y, y = [theta, theta_dot, I_d, I_q]
        # set_inputs must be called before this if the inputs have changed.
        # 机械角位置
        theta = y[0]
        # 机械角速度
        theta_dot = y[1]
        # d轴电流
        I_d = y[2]
        # q轴电流
        I_q = y[3]

        # 转矩
        torque = 3*self.pole_pairs/2 * (self.lambda_m * I_q + (self.L_d - self.L_q)*I_d*I_q) - self.T_load

        if theta_dot == 0 and -1*self.b_coulomb < torque < self.b_coulomb:
            torque = 0

        # theta_dot = theta_dot, no ode here
        # 机械角加速度
        theta_ddot = (1/self.J) * (torque - self.b_viscous * theta_dot - self.b_coulomb * sign(theta_dot))
        # d轴电流对时间的导数
        I_d_dot = self.V_d / self.L_d - self.R / self.L_d * I_d + theta_dot*self.pole_pairs * self.L_q / self.L_d * I_q
        # q轴电流对时间的导数
        I_q_dot = self.V_q / self.L_q - self.R / self.L_q * I_q - theta_dot*self.pole_pairs * self.L_d / self.L_q * I_d - theta_dot*self.pole_pairs * self.lambda_m / self.L_q

        return np.array([theta_dot, theta_ddot, I_d_dot, I_q_dot])

    # 以当前输入推进一个仿真步，V_q 为q轴电压，V_d 为d轴电压，T_load 表示负载转矩
    def single_step_rk(self, V_q, V_d, T_load):
        # given inputs
        self.inputs(V_q, V_d, T_load)
        # 本步积分前的电机状态
        x = (d5065.theta, d5065.theta_dot, d5065.I_d, d5065.I_q)
        ((d5065.theta, d5065.theta_dot, d5065.I_d, d5065.I_q), _) = rk_step(d5065.diff_eqs, 0, x, d5065.diff_eqs(0, x), d5065.dT, A, B, C, d5065.K)

if __name__ == "__main__":
    # 示例电机的仿真实例
    d5065 = motor(J = 1e-4, b_coulomb = 0, b_viscous = 0.01, R = 0.039, L_q = 1.57e-5, L_d = 1.57e-5, KV = 270, pole_pairs = 7, dT = 1/48000)
    # 初始机械位置、角速度和dq轴电流
    x0 = [0,0,0,0]  # initial state of theta, theta_dot, I_d, I_q
    # 依次为负载转矩、d轴电压和q轴电压的输入向量
    u = [0,0,1]     # input for simulation as [T_load, V_d, V_q]
    # t 表示仿真时间，i 表示当前迭代的索引
    t = [i*1/48000 for i in range(12000)] # half second of runtime at Fs=48kHz

    # 数据
    data = d5065.simulate(t=t, u=u, x0=x0)
    # 仿真时间步长
    dT = 1/48000
    # 各状态
    states = []
    # 位置
    pos = []
    # 速度
    vel = []
    # d轴电流
    I_d = []
    # q轴电流
    I_q = []
    pos = data[1]
    vel = data[2]
    I_d = data[3]
    I_q = data[4]

    # fig 为Matplotlib图形对象，axs 表示坐标轴组
    fig, axs = plt.subplots(4)

    axs[0].plot(t, pos)
    axs[0].set_title('pos')
    axs[0].set_ylabel('Theta (eRad)')
    axs[1].plot(t, vel)
    axs[1].set_title('vel')
    axs[1].set_ylabel('Omega (eRad/s)')
    axs[2].plot(t,I_d)
    axs[2].set_title('I_d')
    axs[2].set_ylabel('Current (A)')
    axs[3].plot(t,I_q)
    axs[3].set_title('I_q')
    axs[3].set_ylabel('Current (A)')
    axs[3].set_xlabel('time (s)')

    plt.show()