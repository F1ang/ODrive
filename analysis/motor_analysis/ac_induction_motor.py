
import numpy as np
import matplotlib.pyplot as plt
from scipy.integrate import solve_ivp
from scipy.optimize import least_squares
from engineering_notation import EngNumber

# ---------------------------------- 电机仿真模型建模 ---------------------------------- #

# 文件名
filename = "oscilloscope.csv"

# 使用测试数据
USE_TEST_DATA = False
# 绘制初始
PLOT_INITAL = True
# 执行拟合
DO_FITTING = False
# 绘制进度
PLOT_PROGRESS = False
# 报告进度
REPORT_PROGRESS = True
# 假定转子电阻
assumed_rotor_resistance = 1
# 电机极对数
pole_pairs = 2

class ACMotor():
    """
    Models an induction motor based on Eq 10 in [1].
    [1] https://pdfs.semanticscholar.org/4770/15e472da4c2e05e9ff8c1b921c76a938f786.pdf


    Note: This model refers all rotor quantities to the stator, i.e. the
    quantities are as if the motor had a winding ratio of k = 1.
    """

    # parameters: (name, range)
    # 参数定义
    parameter_definitions = [
        ('stator_inductance', (0, np.inf), 'H'), # aka l_s, [Henry]
        ('stator_resistance', (0, np.inf), 'ohm'), # aka r_s, [Ohm]
        ('rotor_inductance',  (0, np.inf), 'H'), # aka l_r [Henry]
        # ('rotor_resistance',  (0, np.inf), 'ohm'), # aka r_r [Ohm]
        ('mutual_inductance_factor', (0, 1.0), ''), #[unitless] = l_m**2 / (l_s * l_r)
    ]
    # parameter index lookup
    # pl 表示参数名称到向量下标的映射，i 表示当前迭代的索引，r 表示参数定义表中的一项
    pl = {r[0]:i for i, r in enumerate(parameter_definitions)}

    # states: (name, initial_value)
    # 状态定义
    state_definitions = [
        ('stator_current', 0.0), # aka i_s, [A]
        ('rotor_flux', 0.0),     # aka Phi_r, [Wb]
    ] # complex numbers
    # state index lookup
    # 状态名称到向量下标的映射
    sl = {r[0]:i for i, r in enumerate(state_definitions)}

    # 初始化实例，params 表示参数
    def __init__(self, params):
        # 参数
        self.params = params

        # Assigned in run():
        # self.stator_voltage = None
        # self.omega_stator = None
        # self.omega_rotor = None

    # 由模型参数计算定转子互感
    def get_mutual_inductance(self):
        return np.sqrt(
            self.params[ACMotor.pl['mutual_inductance_factor']]
            * self.params[ACMotor.pl['stator_inductance']]
            * self.params[ACMotor.pl['rotor_inductance']]
        )

    # 计算定子电流与转子磁链的复数导数，t 表示采样时刻，y 表示求解器中的复数状态
    def system_function(self, t, y):
        # local shorthand for params
        # 当前的模型参数向量
        p = self.params
        # 参数名称到向量下标的映射
        pl = ACMotor.pl
        # 状态名称到向量下标的映射
        sl = ACMotor.sl

        # rotor_resistance = p[pl['rotor_resistance']] 
        # 转子电阻
        rotor_resistance = assumed_rotor_resistance
        # 互感电感
        mutual_inductance = self.get_mutual_inductance()

        # 转子时间常数
        tau_rotor = p[pl['rotor_inductance']] / rotor_resistance # [s]
        # 耦合系数
        coupling_factor = mutual_inductance / p[pl['rotor_inductance']] # aka k_r [unitless]
        # 折算到定子侧的等效电阻
        r_sigma = p[pl['stator_resistance']] + coupling_factor**2 * rotor_resistance # [Ohm]
        # 漏磁系数
        leakage_factor = 1.0 - mutual_inductance**2 / (p[pl['rotor_inductance']] * p[pl['stator_inductance']]) # aka sigma [unitless]
        # 定子暂态时间常数
        tau_stator_prime = leakage_factor * p[pl['stator_inductance']] / r_sigma # [s]

        # [1] Eq 10a
        # 定子电流的时间导数
        dstator_current_dt = (
                -1.0j * self.omega_stator * tau_stator_prime * y[sl['stator_current']]
                - coupling_factor / (r_sigma * tau_rotor) * (1.0j*self.omega_rotor * tau_rotor - 1.0) * y[sl['rotor_flux']]
                + 1.0 / r_sigma * self.stator_voltage
                - y[sl['stator_current']]
            ) / tau_stator_prime

        # [1] Eq 10b
        # 转子磁链的时间导数
        drotor_flux_dt = (
                -1.0j * (self.omega_stator - self.omega_rotor) * tau_rotor * y[sl['rotor_flux']]
                + mutual_inductance * y[sl['stator_current']]
                - y[sl['rotor_flux']]
            ) / tau_rotor

        return [dstator_current_dt, drotor_flux_dt]

    # 对给定电压和角速度积分求解电机响应，time_series 表示时间序列，voltage 表示电压
    # omega_stator 表示角速度定子，omega_rotor 表示角速度转子
    def run(self, time_series, voltage, omega_stator, omega_rotor):
        # 定子电压
        self.stator_voltage = voltage
        # 角速度定子
        self.omega_stator = omega_stator
        # 角速度转子
        self.omega_rotor = omega_rotor

        # y0 表示定子电流和转子磁链的初始状态，x 表示当前正在读取的记录
        y0 = np.array([x[1] for x in ACMotor.state_definitions], dtype=np.complex)

        # 操作结果
        result = solve_ivp(self.system_function, (time_series[0], time_series[-1]), y0, t_eval=time_series)
        # 求解器中的复数状态
        y = result.y

        # compute derived state
        # 转子电感
        rotor_inductance = self.params[ACMotor.pl['rotor_inductance']]
        # 转子电流
        rotor_current = (1/rotor_inductance) * (y[1] - self.get_mutual_inductance() * y[0])
        return np.vstack((y, rotor_current))

    # 打印参数信息
    def print_parameter_info(self):
        print()
        print('Given parameters:')
        print('pole_pairs = {}'.format(EngNumber(pole_pairs)))
        print('rotor_resistance = {}ohm'.format(EngNumber(assumed_rotor_resistance)))

        print()
        print('Fitted parameters:')
        # i 表示当前迭代的索引，r 表示参数定义表中的一项
        for i, r in enumerate(ACMotor.parameter_definitions):
            print('{} = {}{}'.format(r[0], EngNumber(self.params[i]), r[2]))

        print()
        print('Derived parameters:')
        # 互感电感
        mutual_inductance = motor.get_mutual_inductance()
        # 耦合系数
        coupling_factor = mutual_inductance / self.params[ACMotor.pl['rotor_inductance']]
        # 电机转矩常数
        torque_constant = pole_pairs * coupling_factor * mutual_inductance
        # 电机常数
        motor_constant = torque_constant / (3.0 * self.params[ACMotor.pl['stator_resistance']])
        print('mutual_inductance = {}H'.format(EngNumber(mutual_inductance)))
        print('coupling_factor = {}'.format(EngNumber(coupling_factor)))
        print('torque_constant = {}Nm/A^2'.format(EngNumber(torque_constant)))
        print('motor_constant = {}Nm/W'.format(EngNumber(motor_constant)))

    # 输出仿真末态的电流、磁链和转矩信息，y 表示求解器中的复数状态
    def print_run_info(self, y):
        # 最终定子电流d
        final_stator_current_d = np.real(y[0,-1])
        # 最终定子电流q
        final_stator_current_q = np.imag(y[0,-1])
        # 最终转子磁链d
        final_rotor_flux_d = np.real(y[1,-1])

        # 互感电感
        mutual_inductance = self.get_mutual_inductance()
        # 耦合系数
        coupling_factor = mutual_inductance / self.params[ACMotor.pl['rotor_inductance']]
        # 最终转矩每q安培
        final_torque_per_q_amp = pole_pairs * coupling_factor * final_rotor_flux_d

        print()
        print('Final values:')
        print('final_rotor_flux_d = {}Wb'.format(EngNumber(final_rotor_flux_d)))
        print('final_stator_current_d = {}A'.format(EngNumber(final_stator_current_d)))
        print('final_stator_current_q = {}A'.format(EngNumber(final_stator_current_q)))
        print('final_torque_per_q_amp = {}Nm/A'.format(EngNumber(final_torque_per_q_amp)))

# 绘制数据，t 表示采样时刻，y 表示求解器中的复数状态，ref 表示参考，title 表示标题
def plot_data(t, y, ref, title):
    # fig 为Matplotlib图形对象，ax1 表示主绘图坐标轴，ax2 表示共用横轴的第二个坐标轴
    fig, (ax1, ax2) = plt.subplots(2, sharex=True)
    # 与主图共用时间轴的第二纵轴
    ax1b = ax1.twinx()
    ax1.plot(t, ref, label='Measured current')
    ax1.plot(t, np.real(y[0]), label='Stator current (d)')
    ax1.plot(t, np.imag(y[0]), label='Stator current (q)')
    ax2.plot(t, np.real(y[2]), label='Rotor current (d)')
    ax2.plot(t, np.imag(y[2]), label='Rotor current (q)')
    ax1b.plot(t, 1000*np.real(y[1]), 'C3', label='Rotor flux (d)')
    ax1b.plot(t, 1000*np.imag(y[1]), 'C4', label='Rotor flux (q)')
    ax1.set_xlabel('time [s]')
    ax1.set_ylabel('Current [A]')
    ax1b.set_ylabel('Flux [mWb]')
    ax2.set_ylabel('Current [A]')
    plt.title(title)
    fig.legend()
    plt.show()

# load test data
# 采样时刻
t = np.arange(4096)/8000.0
# 电压步进
voltage_step = 1.0
if USE_TEST_DATA:
    # 打开的文件对象
    with open(filename, 'r') as fp:
        # 当前正在读取的记录
        test_response = np.array([float(x) for x in fp.readlines()])
# 用作拟合参考的实测响应
else: test_response = None


# 用于拟合的初始参数向量
inital_parameters = np.zeros(len(ACMotor.parameter_definitions))
inital_parameters[ACMotor.pl['stator_inductance']] = 7.72181086e-04
inital_parameters[ACMotor.pl['stator_resistance']] = 3.06884624e-02
inital_parameters[ACMotor.pl['rotor_inductance']] = assumed_rotor_resistance*6.82013522e-02
# inital_parameters[ACMotor.pl['rotor_resistance']] = 1.0e-0
# inital_parameters[ACMotor.pl['mutual_inductance']] = 2.40e-4
inital_parameters[ACMotor.pl['mutual_inductance_factor']] = 8.68671978e-01

# inital_parameters[ACMotor.pl['stator_resistance']] = 1.298
# inital_parameters[ACMotor.pl['stator_inductance']] = 0.157228647
# inital_parameters[ACMotor.pl['rotor_resistance']] = 0.975052932
# inital_parameters[ACMotor.pl['rotor_inductance']] = 0.16674423623999998
# inital_parameters[ACMotor.pl['mutual_inductance']] = 0.157221177

# Plot initial run
if PLOT_INITAL:
    print()
    print('Initial run:')
    # 电机
    motor = ACMotor(inital_parameters)
    motor.print_parameter_info()

    # 求解器中的复数状态
    y = motor.run(
        time_series = t,
        voltage = voltage_step,
        omega_stator = 0,
        omega_rotor= 0)
    motor.print_run_info(y)
    plot_data(t, y, test_response, 'initial')


# Fit to data
# 返回实测与模型定子电流之差供拟合使用，params 表示参数
def get_residuals(params):
    if REPORT_PROGRESS: print(params)
    # 电机
    motor = ACMotor(params)
    # 求解器中的复数状态
    y = motor.run(
        time_series = t,
        voltage = voltage_step,
        omega_stator = 0,
        omega_rotor= 0)
    
    # 残差
    residuals = test_response - np.real(y[0])
    # 残差平方和
    fitness = sum(residuals**2)
    if REPORT_PROGRESS: print(fitness)

    if PLOT_PROGRESS:
        plot_data(t, y, test_response, 'progress')
    
    return residuals

if DO_FITTING:
    print()
    print('Fitting parameters:')
    # 优化结果
    optiresult = least_squares(get_residuals, inital_parameters,
        bounds=list(zip(*[x[1] for x in ACMotor.parameter_definitions])),
        x_scale='jac',
        diff_step = 1e-2 * np.array([
            7.58192590e-04,
            3.07166671e-02,
            6.85207075e-02,
            # 4.66461518e+00,
            8.67540012e-01])
    )
    print(optiresult.message)

    motor = ACMotor(optiresult.x)
    motor.print_parameter_info()

    y = motor.run(
        time_series = t,
        voltage = voltage_step,
        omega_stator = 0,
        omega_rotor= 0)
    motor.print_run_info(y)
    plot_data(t, y, test_response, 'final')

