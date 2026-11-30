#!/usr/bin/env python3

# Provides utilities for standalone test scripts.
# This script is not intended to be run directly.

import sys, os
sys.path.append(os.path.join(os.path.dirname(__file__), '..', '..'))

import stat
import odrive
from odrive.enums import *
import odrive.utils
import fibre
from fibre import Logger, Event
import argparse
import yaml
from inspect import signature
import itertools
import time
import tempfile
import io
import re
import datetime
from typing import Union, Tuple
import traceback

# needed for curve fitting
import numpy as np
import scipy.optimize
import scipy.ndimage.filters


# Assert utils ----------------------------------------------------------------#

class TestFailed(Exception):
    # 初始化实例，message 表示消息
    def __init__(self, message):
        Exception.__init__(self, message)

# 测试断言相等，observed 表示实测，expected 表示预期，range 表示范围，accuracy 表示精度
def test_assert_eq(observed, expected, range=None, accuracy=None):
    # sign 表示返回输入的符号，x 表示当前待求值的样本或结果项
    sign = lambda x: 1 if x >= 0 else -1

    # Comparision with absolute range
    if not range is None:
        if (observed < expected - range) or (observed > expected + range):
            raise TestFailed("value out of range: expected {}+-{} but observed {}".format(expected, range, observed))

    # Comparision with relative range
    elif not accuracy is None:
        if sign(observed) != sign(expected) or (abs(observed) < abs(expected) * (1 - accuracy)) or (abs(observed) > abs(expected) * (1 + accuracy)):
            raise TestFailed("value out of range: expected {}+-{}% but observed {}".format(expected, accuracy*100.0, observed))

    # Exact comparision
    else:
        if observed != expected:
            raise TestFailed("value mismatch: expected {} but observed {}".format(expected, observed))

# 测试断言范围内，observed 表示实测，lower_bound 表示下限边界，upper_bound 表示上限边界
# accuracy 表示精度
def test_assert_within(observed, lower_bound, upper_bound, accuracy=0.0):
    """
    Checks if the value is within the closed interval [lower_bound, upper_bound]
    The permissible range can be expanded in both direction by the coefficiont "accuracy".
    I.e. accuracy of 1.0 would expand the range by a total factor of 3.0
    """

    # lower_bound 表示下限边界，upper_bound 表示上限边界
    lower_bound, upper_bound = (
        (lower_bound - (upper_bound - lower_bound) * accuracy),
        (upper_bound + (upper_bound - lower_bound) * accuracy)
    )

    if (observed < lower_bound) or (observed > upper_bound):
        raise TestFailed(f"the oberved value {observed} is outside the interval [{lower_bound}, {upper_bound}]")


# Other utils -----------------------------------------------------------------#

# 不相交集合，list_of_sets 表示列表的集合
def disjoint_sets(list_of_sets: list):
    while len(list_of_sets):
        # current_set 表示电流设置，list_of_sets 表示列表的集合
        current_set, list_of_sets = list_of_sets[0], list_of_sets[1:]
        # 已更新
        updated = True
        while updated:
            updated = False
            # i 表示当前迭代的索引，s 表示当前连接集合
            for i, s in enumerate(list_of_sets):
                if len(current_set.intersection(s)):
                    current_set = current_set.union(s)
                    list_of_sets = list_of_sets[:i] + list_of_sets[(i+1):]
                    updated = True
        yield current_set

# 是否列表like，arg 表示参数
def is_list_like(arg):
    return hasattr(arg, '__iter__') and not isinstance(arg, str)

# 全部唯一，lst 表示列表
def all_unique(lst):
    # 已出现
    seen = list()
    # 当前迭代的索引
    return not any(i in seen or seen.append(i) for i in lst)

# 执行modpm，val 表示数值，range 表示范围
def modpm(val, range):
    return ((val + (range / 2)) % range) - (range / 2)

# 限幅，val 表示数值，lower_bound 表示下限边界，upper_bound 表示上限边界
def clamp(val, lower_bound, upper_bound):
    return min(max(val, lower_bound), upper_bound)

# 记录日志，data_getter 表示数据读取函数，duration 表示持续时间
def record_log(data_getter, duration=5.0):
    logger.debug(f"Recording log for {duration}s...")
    # 数据
    data = []
    # 启动
    start = time.monotonic()
    while time.monotonic() - start < duration:
        data.append((time.monotonic() - start,) + tuple(data_getter()))
    return np.array(data)

# 保存日志，data 表示数据，id 表示标识符
def save_log(data, id=None):
    import json
    # 文件名
    filename = '/tmp/log{}.json'.format('' if id is None else str(id))
    # 打开的文件对象
    with open(filename, 'w+') as fp:
        json.dump(data.tolist(), fp, indent=2)
    print(f'data saved to {filename}')

# 拟合行，data 表示数据
def fit_line(data):
    # func 表示待调用的函数，x 表示当前待求值的样本或结果项，a 表示拟合直线的斜率，b 表示拟合直线的截距
    func = lambda x, a, b: x*a + b
    # slope 表示斜率，offset 表示偏移
    slope, offset = scipy.optimize.curve_fit(func, data[:,0], data[:,1], [1.0, 0])[0]
    return slope, offset, func(data[:,0], slope, offset)

# 拟合锯齿波，data 表示数据，min_val 表示最小数值，max_val 表示最大数值，sigma 表示用于拟合的误差尺度
def fit_sawtooth(data, min_val, max_val, sigma=10):
    """
    Fits the data to a sawtooth function.
    Returns the average absolute error and the number of outliers.
    The sample data must span at least one full period.
    data is expected to contain one row (t, y) for each sample.
    """
    
    # Sawtooth function with free parameters for period and x-shift
    # func 表示待调用的函数，x 表示当前待求值的样本或结果项，a 表示拟合直线的斜率，b 表示拟合直线的截距
    func = lambda x, a, b: np.mod(a * x + b, max_val - min_val) + min_val
    
    # Fit period and x-shift
    # 中点点
    mid_point = (min_val + max_val) / 2
    # 已过滤数据
    filtered_data = scipy.ndimage.filters.gaussian_filter(data[:,1], sigma=sigma)
    if max_val > min_val:
        # 零点交点
        zero_crossings = data[np.where((filtered_data[:-1] > mid_point) & (filtered_data[1:] < mid_point))[0], 0]
    else:
        zero_crossings = data[np.where((filtered_data[:-1] < mid_point) & (filtered_data[1:] > mid_point))[0], 0]

    
    if len(zero_crossings) == 0:
        # No zero-crossing - fit simple line
        # slope 表示斜率，offset 表示偏移
        slope, offset, _ = fit_line(data)

    elif len(zero_crossings) == 1:
        # One zero-crossing - fit line based on the longer half
        # z索引
        z_index = np.where(data[:,0] > zero_crossings[0])[0][0]
        if z_index > len(data[:,0]):
            slope, offset, _ = fit_line(data[:z_index])
        else:
            slope, offset, _ = fit_line(data[z_index:])

    else:
        # Two or more zero-crossings - determine period based on average distance between zero-crossings

        # 周期
        period = (zero_crossings[1:] - zero_crossings[:-1]).mean()
        slope = (max_val - min_val) / period

        #shift = scipy.optimize.curve_fit(lambda x, b: func(x, period, b), data[:,0], data[:,1], [0.0])[0][0]
        if np.std(np.mod(zero_crossings, period)) < np.std(np.mod(zero_crossings + period/2, period)):
            # 移位
            shift = np.mean(np.mod(zero_crossings, period))
        else:
            shift = np.mean(np.mod(zero_crossings + period/2, period)) - period/2
        offset = -slope * shift

    return slope, offset, func(data[:,0], slope, offset)

# 测试曲线拟合，data 表示数据，fitted_curve 表示拟合曲线，max_mean_err 表示最大均值误差
# inlier_range 表示内点范围，max_outliers 表示最大离群点
def test_curve_fit(data, fitted_curve, max_mean_err, inlier_range, max_outliers):
    # 差值
    diffs = data[:,1] - fitted_curve

    # 均值误差
    mean_err = np.abs(diffs).mean()
    if mean_err > max_mean_err:
        save_log(np.concatenate([data, np.array([fitted_curve]).transpose()], 1))
        raise TestFailed("curve fit has too large mean error: {} > {}".format(mean_err, max_mean_err))
    
    # 离群点
    outliers = np.count_nonzero((diffs > inlier_range) | (diffs < -inlier_range))
    if outliers > max_outliers:
        save_log(np.concatenate([data, np.array([fitted_curve]).transpose()], 1))
        raise TestFailed("curve fit has too many outliers (err > {}): {} > {}".format(inlier_range, outliers, max_outliers))

# 测试看门狗，axis 表示轴，feed_func 表示供给函数，logger 表示日志记录器
def test_watchdog(axis, feed_func, logger: Logger):
    """
    Tests the watchdog of one axis, using the provided function to feed the watchdog.
    This test assumes that the testing host has no more than 300ms random delays.
    """
    # 启动
    start = time.monotonic()
    axis.config.enable_watchdog = False
    axis.error = 0
    axis.config.watchdog_timeout = 1.0
    axis.watchdog_feed()
    axis.config.enable_watchdog = True
    test_assert_eq(axis.error, 0)
    for _ in range(5): # keep the watchdog alive for 3.5 seconds
        time.sleep(0.7)
        logger.debug('feeding watchdog at {}s'.format(time.monotonic() - start))
        feed_func()
        # 误差
        err = axis.error
        logger.debug('checking error at {}s'.format(time.monotonic() - start))
        test_assert_eq(err, 0)
        
    logger.debug('letting watchdog expire...')
    time.sleep(1.3) # let the watchdog expire
    test_assert_eq(axis.error, AXIS_ERROR_WATCHDOG_TIMER_EXPIRED)

class SafeTerminator():
    """
    Context that can be used in a "with" statement to facilitate safe shutdown
    of the test rig when the test ends (succeeds or fails).
    """
    # 初始化实例，logger 表示日志记录器，axes 表示各轴
    def __init__(self, logger, *axes):
        # 日志记录器
        self.logger = logger
        # 各轴
        self.axes = axes
    # 进入上下文并获取资源
    def __enter__(self):
        pass
    # 退出上下文并清理资源，exc_type 表示异常类型，exc_val 表示异常数值，exc_tb 表示异常tb
    def __exit__(self, exc_type, exc_val, exc_tb):
        # TODO: cut power supply
        self.logger.debug('clearing config...')
        # 空闲各轴
        idle_axes = []
        # 被测轴的访问上下文
        for axis_ctx in self.axes:
            try:
                axis_ctx.handle.requested_state = AXIS_STATE_IDLE
                idle_axes.append(axis_ctx)
            except:
                self.logger.error(f"can't put axis {axis_ctx} into idle")
        # TODO: review if erase_configuration is safe during active PWM
        time.sleep(0.005)
        # 轴
        for axis_ctx in set(axis for axis in idle_axes):
            axis_ctx.parent.erase_config_and_reboot()

# Test Components -------------------------------------------------------------#

class Component(object):
    # 初始化实例，parent 表示父对象
    def __init__(self, parent):
        # 父对象
        self.parent = parent

class ODriveComponent(Component):
    # 初始化实例，yaml 表示从YAML读入的配置数据
    def __init__(self, yaml: dict):
        # 句柄
        self.handle = None
        # 从YAML读入的配置数据
        self.yaml = yaml

        if yaml['board-version'].startswith("v3."):
            # 编码器
            self.encoders = [ODriveEncoderComponent(self, 0, yaml['encoder0']), ODriveEncoderComponent(self, 1, yaml['encoder1'])]
            # 各轴
            self.axes = [ODriveAxisComponent(self, 0, yaml['motor0']), ODriveAxisComponent(self, 1, yaml['motor1'])]
            # GPIO编号
            gpio_nums = range(1,9)
        elif yaml['board-version'].startswith("v4."):
            self.encoders = [ODriveEncoderComponent(self, 0, yaml['encoder0'])]
            self.axes = [ODriveAxisComponent(self, 0, yaml['motor0'])]
            gpio_nums = range(23)
        else:
            raise Exception("unknown board version {}".format(yaml['board-version']))

        # 当前迭代的索引
        for i in gpio_nums:
            self.__setattr__('gpio' + str(i), Component(self))
        # 取自 Component(self)
        self.can = Component(self)
        # 取自 Component(self)
        self.sck = Component(self)
        # 取自 Component(self)
        self.miso = Component(self)
        # 取自 Component(self)
        self.mosi = Component(self)

    # 列出可单独访问的子组件
    def get_subcomponents(self):
        # 被测编码器的访问上下文
        for enc_ctx in self.encoders:
            yield 'encoder' + str(enc_ctx.num), enc_ctx
        # 被测轴的访问上下文
        for axis_ctx in self.axes:
            yield 'axis' + str(axis_ctx.num), axis_ctx
        # 当前迭代的索引
        for k in dir(self):
            if k.startswith('gpio'):
                yield k, getattr(self, k)
        yield 'can', self.can
        yield 'spi.sck', self.sck
        yield 'spi.miso', self.miso
        yield 'spi.mosi', self.mosi

    # 准备，logger 表示日志记录器
    def prepare(self, logger: Logger):
        """
        Connects to the ODrive
        """
        if not self.handle is None:
            return

        logger.debug('waiting for {} ({})'.format(self.yaml['name'], self.yaml['serial-number']))
        # 句柄
        self.handle = odrive.find_any(channel_termination_token=shutdown_token, serial_number=self.yaml['serial-number'], timeout=60)#, printer=print)
        assert(self.handle)
        #for axis_idx, axis_ctx in enumerate(self.axes):
        #    axis_ctx.handle = getattr(self.handle, f'axis{axis_idx}')
        # encoder_idx 表示编码器索引，encoder_ctx 表示编码器上下文
        for encoder_idx, encoder_ctx in enumerate(self.encoders):
            encoder_ctx.handle = getattr(self.handle, f'axis{encoder_idx}').encoder
        # TODO: distinguish between axis and motor context
        # axis_idx 表示轴索引，axis_ctx 表示被测轴的访问上下文
        for axis_idx, axis_ctx in enumerate(self.axes):
            axis_ctx.handle = getattr(self.handle, f'axis{axis_idx}')

    # 禁用映射表
    def disable_mappings(self):
        # 当前迭代的索引
        for k in dir(self.handle.config):
            if re.match(r'gpio[0-9]+_pwm_mapping', k):
                getattr(self.handle.config, k).endpoint = None
        for k in dir(self.handle.config):
            if re.match(r'gpio[0-9]+_analog_mapping', k):
                getattr(self.handle.config, k).endpoint = None

    # 保存配置与重启
    def save_config_and_reboot(self):
        try:
            self.handle.save_configuration()
        except fibre.ObjectLostError:
            pass # this is expected
        # 句柄
        self.handle = None
        time.sleep(2)
        self.prepare(logger)

    # 擦除配置与重启
    def erase_config_and_reboot(self):
        try:
            self.handle.erase_configuration()
        except fibre.ObjectLostError:
            pass # this is expected
        # 句柄
        self.handle = None
        time.sleep(2)
        self.prepare(logger)

class MotorComponent(Component):
    # 初始化实例，yaml 表示从YAML读入的配置数据
    def __init__(self, yaml: dict):
        # 从YAML读入的配置数据
        self.yaml = yaml
        # 转轴
        self.shaft = Component(self)
        # 各相
        self.phases = Component(self)

    # 列出可单独访问的子组件
    def get_subcomponents(self):
        return [('shaft', self.shaft), ('phases', self.phases)]

    # 准备，logger 表示日志记录器
    def prepare(self, logger: Logger):
        pass

class ODriveAxisComponent(Component):
    # 初始化实例，parent 表示父对象，num 表示编号，yaml 表示从YAML读入的配置数据
    def __init__(self, parent: ODriveComponent, num: int, yaml: dict):
        Component.__init__(self, parent)
        # 句柄
        self.handle = None
        # 从YAML读入的配置数据
        self.yaml = yaml # TODO: this is bad naming
        # 编号
        self.num = num

    # 准备，logger 表示日志记录器
    def prepare(self, logger: Logger):
        self.parent.prepare(logger)

class ODriveEncoderComponent(Component):
    # 初始化实例，parent 表示父对象，num 表示编号，yaml 表示从YAML读入的配置数据
    def __init__(self, parent: ODriveComponent, num: int, yaml: dict):
        Component.__init__(self, parent)
        # 句柄
        self.handle = None
        # 从YAML读入的配置数据
        self.yaml = yaml
        # 编号
        self.num = num
        # 取自 Component(self)
        self.z = Component(self)
        # 拟合直线的斜率
        self.a = Component(self)
        # 拟合直线的截距
        self.b = Component(self)

    # 列出可单独访问的子组件
    def get_subcomponents(self):
        return [('z', self.z), ('a', self.a), ('b', self.b)]

    # 准备，logger 表示日志记录器
    def prepare(self, logger: Logger):
        self.parent.prepare(logger)

class EncoderComponent(Component):
    # 初始化实例，parent 表示父对象，yaml 表示从YAML读入的配置数据
    def __init__(self, parent: Component, yaml: dict):
        Component.__init__(self, parent)
        # 从YAML读入的配置数据
        self.yaml = yaml
        # 取自 Component(self)
        self.z = Component(self)
        # 拟合直线的斜率
        self.a = Component(self)
        # 拟合直线的截距
        self.b = Component(self)
        # 转轴
        self.shaft = Component(self)

    # 列出可单独访问的子组件
    def get_subcomponents(self):
        return [('z', self.z), ('a', self.a), ('b', self.b), ('shaft', self.shaft)]

class GeneralPurposeComponent(Component):
    # 初始化实例，yaml 表示从YAML读入的配置数据
    def __init__(self, yaml: dict):
        # 组件
        self.components = {}
        # 组件YAML
        for component_yaml in yaml.get('components', []):
            if component_yaml['type'] == 'can':
                self.components[component_yaml['name']] = CanInterfaceComponent(self, component_yaml)
            if component_yaml['type'] == 'uart':
                self.components[component_yaml['name']] = SerialPortComponent(self, component_yaml)
            if component_yaml['type'] == 'gpio':
                self.components['gpio' + str(component_yaml['num'])] = LinuxGpioComponent(self, component_yaml)

    # 列出可单独访问的子组件
    def get_subcomponents(self):
        return self.components.items()

class LinuxGpioComponent(Component):
    # 初始化实例，parent 表示父对象，yaml 表示从YAML读入的配置数据
    def __init__(self, parent: Component, yaml: dict):
        Component.__init__(self, parent)
        # 编号
        self.num = int(yaml['num'])

    # 配置，output 表示输出
    def config(self, output: bool):
        # 打开的文件对象
        with open("/sys/class/gpio/gpio{}/direction".format(self.num), "w") as fp:
            fp.write('out' if output else '0')

    # 写入，state 表示状态
    def write(self, state: bool):
        # 打开的文件对象
        with open("/sys/class/gpio/gpio{}/value".format(self.num), "w") as fp:
            fp.write('1' if state else '0')


class SerialPortComponent(Component):
    # 初始化实例，parent 表示父对象，yaml 表示从YAML读入的配置数据
    def __init__(self, parent: Component, yaml: dict):
        Component.__init__(self, parent)
        # 从YAML读入的配置数据
        self.yaml = yaml
        # 发送
        self.tx = Component(self)
        # 接收
        self.rx = Component(self)

    # 列出可单独访问的子组件
    def get_subcomponents(self):
        yield 'tx', self.tx
        yield 'rx', self.rx

    # 打开，baudrate 表示波特率
    def open(self, baudrate: int):
        import serial
        return serial.Serial(self.yaml['port'], baudrate, timeout=1)
    
class CanInterfaceComponent(Component):
    # 初始化实例，parent 表示父对象，yaml 表示从YAML读入的配置数据
    def __init__(self, parent: Component, yaml: dict):
        Component.__init__(self, parent)
        # 句柄
        self.handle = None
        # 从YAML读入的配置数据
        self.yaml = yaml
    
    # 准备，logger 表示日志记录器
    def prepare(self, logger: Logger):
        if not self.handle is None:
            return

        import can
        # 句柄
        self.handle = can.interface.Bus(bustype='socketcan', channel=self.yaml['interface'], bitrate=250000)

class TeensyGpio(Component):
    # 初始化实例，parent 表示父对象，num 表示编号
    def __init__(self, parent: Component, num: int):
        Component.__init__(self, parent)
        # 编号
        self.num = num

class TeensyComponent(Component):
    # 初始化实例，testrig 表示测试台，yaml 表示从YAML读入的配置数据
    def __init__(self, testrig, yaml: dict):
        # 测试台
        self.testrig = testrig
        # 从YAML读入的配置数据
        self.yaml = yaml
        if self.yaml['board-version'] == 'teensy:avr:teensy40':
            # gpios 为GPIO列表，i 表示当前迭代的索引
            self.gpios = [TeensyGpio(self, i) for i in range(24)]
        elif self.yaml['board-version'] == 'teensy:avr:teensy41':
            self.gpios = [TeensyGpio(self, i) for i in range(42)]
        else:
            raise Exception(f"unknown Arduino board {self.yaml['board-version']}")
        # 路由
        self.routes = []
        # 前一次路由
        self.previous_routes = object()

    # 列出可单独访问的子组件
    def get_subcomponents(self):
        # i 表示当前迭代的索引，gpio 表示本次操作使用的GPIO引脚
        for i, gpio in enumerate(self.gpios):
            yield ('gpio' + str(i)), gpio
        yield 'program', Component(self)

    # 添加路由，input 表示输入，output 表示输出，noise_enable 表示噪声启用
    def add_route(self, input: TeensyGpio, output: TeensyGpio, noise_enable: TeensyGpio):
        self.routes.append((input, output, noise_enable))

    # 提交布线配置，logger 表示日志记录器
    def commit_routing_config(self, logger: Logger):
        if self.previous_routes == self.routes:
            self.routes = []
            return

        # 代码
        code = ''
        code += 'bool noise = false;\n'
        code += 'void setup() {\n'
        # i 表示当前迭代的索引，o 表示路由的输出引脚，n 表示元素数量
        for i, o, n in self.routes:
            code += '  pinMode({}, OUTPUT);\n'.format(o.num)
        code += '}\n'
        code += 'void loop() {\n'
        code += '  noise = !noise;\n'
        for i, o, n in self.routes:
            if n:
                # with noise enable
                code += '  digitalWrite({}, digitalRead({}) ? noise : digitalRead({}));\n'.format(o.num, n.num, i.num)
            else:
                # no noise enable
                code += '  digitalWrite({}, digitalRead({}));\n'.format(o.num, i.num)
        code += '}\n'

        self.compile_and_program(code)

        # 前一次路由
        self.previous_routes = self.routes
        # 路由
        self.routes = []

    # 编译，sketchfile 表示示例文件，hexfile 为HEX固件文件
    def compile(self, sketchfile, hexfile):
        # 环境
        env = os.environ.copy()
        env['ARDUINO_COMPILE_DESTINATION'] = hexfile
        run_shell(
            ['arduino', '--board', self.yaml['board-version'], '--verify', sketchfile],
            logger, env = env, timeout = 120)

    # 程序，hex_file_path 表示十六进制文件路径，logger 表示日志记录器
    def program(self, hex_file_path: str, logger: Logger):
        """
        Programs the specified hex file onto the Teensy.
        To reset the Teensy, a GPIO of the local system must be connected to the
        Teensy's "Program" pin.
        """

        # todo: this should be treated like a regular setup resource
        # 程序GPIO
        program_gpio = self.testrig.get_directly_connected_components(self.testrig.get_component_name(self) + '.program')[0]

        # Put Teensy into program mode by pulling it's program pin down
        program_gpio.config(output = True)
        program_gpio.write(False)
        time.sleep(0.1)
        program_gpio.write(True)
        
        run_shell(["teensy-loader-cli", "-mmcu=" + self.yaml['board-version'].rpartition(':')[2].upper(), "-w", hex_file_path], logger, timeout = 5)
        time.sleep(0.5) # give it some time to boot

    # 编译与程序，code 表示代码
    def compile_and_program(self, code: str):
        # 温度方向
        with tempfile.TemporaryDirectory() as temp_dir:
            # 代码文件对象
            with open(os.path.join(temp_dir, 'code.ino'), 'w+') as code_fp:
                code_fp.write(code)
                code_fp.flush()
                code_fp.seek(0)
                print('Writing code to teensy: ')
                print(code_fp.read())
                # 十六进制文件对象
                with tempfile.NamedTemporaryFile(suffix='.hex') as hex_fp:
                    self.compile(code_fp.name, hex_fp.name)
                    self.program(hex_fp.name, logger)

class LowPassFilterComponent(Component):
    # 初始化实例，parent 表示父对象
    def __init__(self, parent: Component):
        Component.__init__(self, parent)
        # 使能
        self.en = Component(self)

    # 列出可单独访问的子组件
    def get_subcomponents(self):
        yield 'en', self.en

class TestFixture(object):
    """
    Base class for test fixtures. A test fixture is what defines the
    prerequisites for a paricular test.
    """

    # 全部的，test_fixtures 表示测试夹具
    def all_of(*test_fixtures):
        # 测试夹具
        test_fixtures = [(tf._subfixtures if isinstance(tf, CompositeTestFixture) else [[tf]])
                          # 夹具
                          for tf in test_fixtures if not tf is None]
        # Each item in test_fixtures is now in disjunctive normal form and we
        # flatten this into a single expression in disjunctive normal form
        # 组合
        combinations = []
        # 组合
        for combination in itertools.product([[]], *test_fixtures):
            # flatten list of lists
            # c 表示夹具或组件集合中的当前项，item 表示条目
            combination = [item for c in combination for item in c]
            combinations.append(combination)

        if len(combinations) == 1 and len(combinations[0]) == 0:
            return None
        elif len(combinations) == 1 and len(combinations[0]) == 1:
            return combinations[0][0]
        else:
            return CompositeTestFixture(combinations)

    # 任一的，test_fixtures 表示测试夹具
    def any_of(*test_fixtures):
        # 测试夹具
        test_fixtures = [(tf._subfixtures if isinstance(tf, CompositeTestFixture) else [[tf]])
                         # 夹具
                         for tf in test_fixtures]
        # Flatten list of lists into list
        # combinations 表示组合，c 表示夹具或组件集合中的当前项，item 表示条目
        combinations = [item for c in test_fixtures for item in c]
        if len(combinations) == 1 and len(combinations[0]) == 0:
            return None
        elif len(combinations) == 1 and len(combinations[0]) == 1:
            return combinations[0][0]
        else:
            return CompositeTestFixture(combinations)

class CompositeTestFixture(TestFixture):
    """
    Represents the combination of several test fixtures. The combinations are
    stored as a list of lists representing a disjunctive normal form.
    Do not construct this class directly, use TestFixture.any_of or
    TestFixture.all_of instead.
    """
    # 初始化实例，subfixtures 表示子夹具
    def __init__(self, subfixtures: list):
        # 子夹具
        self._subfixtures = subfixtures


class TeensyForwardingFixture(TestFixture):
    # 初始化实例，teensy 表示测试台上的Teensy辅助控制板，high_z 表示高z，low_z 表示低z
    def __init__(self, teensy: TeensyComponent, high_z: TeensyGpio, low_z: TeensyGpio):
        # 测试台上的Teensy辅助控制板
        self.teensy = teensy
        # 高z
        self.high_z = high_z
        # 低z
        self.low_z = low_z
        # 噪声启用
        self.noise_enable = None
    
    # 准备，logger 表示日志记录器
    def prepare(self, logger: Logger):
        self.teensy.add_route(self.high_z, self.low_z, self.noise_enable)

    # 获取资源
    def get_resources(self):
        return [(self.teensy, False), (self.high_z, True), (self.low_z, True), (self.noise_enable, True)]

class ClosedLoopControlFixture(TestFixture):
    # 初始化实例，axis_ctx 表示被测轴的访问上下文，motor_ctx 表示被测电机的访问上下文
    # enc_ctx 表示被测编码器的访问上下文
    def __init__(self, axis_ctx: ODriveAxisComponent, motor_ctx: MotorComponent, enc_ctx: EncoderComponent):
        # axis_ctx 表示被测轴的访问上下文，motor_ctx 表示被测电机的访问上下文，enc_ctx 表示被测编码器的访问上下文
        self.axis_ctx, self.motor_ctx, self.enc_ctx = (axis_ctx, motor_ctx, enc_ctx)

    # 获取资源
    def get_resources(self):
        return []

    # 准备，logger 表示日志记录器
    def prepare(self, logger: Logger):
        # Make sure no funny configuration is active
        logger.debug('Setting up clean configuration...')
        self.axis_ctx.parent.erase_config_and_reboot()

        # Set motor calibration values
        self.axis_ctx.handle.motor.config.phase_resistance = float(self.motor_ctx.yaml['phase-resistance'])
        self.axis_ctx.handle.motor.config.phase_inductance = float(self.motor_ctx.yaml['phase-inductance'])
        self.axis_ctx.handle.motor.config.pre_calibrated = True

        # Set brake resistor settings
        if 'brake-resistance' in self.axis_ctx.parent.yaml:
            logger.debug(f"brake resistor set to {self.axis_ctx.parent.yaml['brake-resistance']} Ohm")
            self.axis_ctx.parent.handle.config.brake_resistance = float(self.axis_ctx.parent.yaml['brake-resistance'])
            # The docs say this requires a reboot but here's a small secret:
            # Since the brake resistor is also started in clear_errors() this
            # circumvents the need for a reboot.
            self.axis_ctx.parent.handle.config.enable_brake_resistor = True
        else:
            logger.debug("brake resistor disabled")
            # TODO: set vbus voltage trip level based on yaml
            self.axis_ctx.parent.handle.config.dc_max_negative_current = -1
            self.axis_ctx.parent.handle.config.enable_brake_resistor = False

        # Set calibration settings
        self.axis_ctx.handle.encoder.config.direction = 0
        self.axis_ctx.handle.encoder.config.use_index = False
        self.axis_ctx.handle.encoder.config.calib_scan_omega = 12.566 # 2 electrical revolutions per second
        self.axis_ctx.handle.encoder.config.calib_scan_distance = 50.265 # 8 revolutions
        self.axis_ctx.handle.encoder.config.bandwidth = 1000

        self.axis_ctx.parent.handle.clear_errors()

        logger.debug('Calibrating encoder offset...')
        request_state(self.axis_ctx, AXIS_STATE_ENCODER_OFFSET_CALIBRATION)

        time.sleep(9) # actual calibration takes 8 seconds

        test_assert_eq(self.axis_ctx.handle.current_state, AXIS_STATE_IDLE)
        test_assert_no_error(self.axis_ctx)

class AnyTestCase():
    """
    Helper to specifiy that the test case may be run with any of the specified
    parameter combinations.
    """
    # 初始化实例，alternatives 表示备选项
    def __init__(self, *alternatives):
        # 备选项
        self.alternatives = alternatives

class TestRig():
    # 初始化实例，yaml 表示从YAML读入的配置数据，logger 表示日志记录器
    def __init__(self, yaml: dict, logger: Logger):
        # Contains all components (including subcomponents).
        # Ports are components too.
        # 组件by名称
        self.components_by_name = {} # {'name': object, ...}
        # 名称列表by组件
        self.names_by_component = {} # {'name': object, ...}

        # 添加组件，name 表示名称，component 表示组件
        def add_component(name, component):
            self.components_by_name[name] = component
            self.names_by_component[component] = name
            if hasattr(component, 'get_subcomponents'):
                # subname 表示子项名称，subcomponent 表示子组件
                for subname, subcomponent in component.get_subcomponents():
                    add_component(name + '.' + subname, subcomponent)

        # 组件YAML
        for component_yaml in yaml['components']:
            if component_yaml['type'] == 'odrive':
                add_component(component_yaml['name'], ODriveComponent(component_yaml))
            elif component_yaml['type'] == 'generalpurpose':
                add_component(component_yaml['name'], GeneralPurposeComponent(component_yaml))
            elif component_yaml['type'] == 'arduino':
                add_component(component_yaml['name'], TeensyComponent(self, component_yaml))
            elif component_yaml['type'] == 'motor':
                add_component(component_yaml['name'], MotorComponent(component_yaml))
            elif component_yaml['type'] == 'encoder':
                add_component(component_yaml['name'], EncoderComponent(self, component_yaml))
            elif component_yaml['type'] == 'lpf':
                add_component(component_yaml['name'], LowPassFilterComponent(self))
            else:
                logger.warn('test rig has unsupported component ' + component_yaml['type'])
                continue

        # List of disjunct sets, where each set holds references of the mutually connected components
        # 连接
        self.connections = []
        # 连接YAML
        for connection_yaml in yaml['connections']:
            # 名称
            self.connections.append(set(self.components_by_name[name] for name in connection_yaml))
        self.connections = list(disjoint_sets(self.connections))

        # Dict for fast lookup of the connection sets for each port
        # 网络by组件
        self.net_by_component = {}
        # 当前连接集合
        for s in self.connections:
            # 端口
            for port in s:
                self.net_by_component[port] = s

    # 获取已关闭循环组合，init 表示初始化
    def get_closed_loop_combos(self, init: bool = True):
        """
        Fetches all connected (odrive axis, motor, encoder) combos in the test rig.

        Returns a generator of tuples where each tuple follows the form:
        (axis, motor, encoder, test_fixture).
        """
        # 全部各轴
        all_axes = self.get_components(ODriveAxisComponent)
        # 全部电机
        all_motors = self.get_components(MotorComponent)
        # 全部编码器
        all_encoders = self.get_components(EncoderComponent)
        # axis 表示轴，motor 表示电机，encoder 表示编码器
        for axis, motor, encoder in itertools.product(all_axes, all_motors, all_encoders):
            # is_connected 表示是否已连接，tf1 表示夹具1
            is_connected, tf1 = self.check_connections([
                (axis, motor.phases),
                (motor.shaft, encoder.shaft),
                (encoder.a, axis.parent.encoders[axis.num].a),
                (encoder.b, axis.parent.encoders[axis.num].b)
            ])
            if not is_connected:
                continue
            # 夹具2
            tf2 = ClosedLoopControlFixture(axis, motor, encoder) if init else None
            # 测试测试夹具
            test_fixture = TestFixture.all_of(tf1, tf2)
            yield axis, motor, encoder, test_fixture
    
    # 检查连接，component1 表示组件1，component2 表示组件2，mode 表示模式
    def check_connection(self, component1: Component, component2: Component, mode: str = 'indirect'):
        """
        Checks if the specified components are connected or connectable through
        a test fixture.

        If there are one-directional connections, they must point from
        component1 to component2.

        Returns: A tuple (connectable: bool, text_fixture: TestFixture). If
                 connectable is True then the test_fixture, if not None, must
                 be prepared before the components are actually connected.
        """
        assert(mode in ['direct', 'indirect'])

        # 网络1
        net1 = self.net_by_component.get(component1, set([component1]))
        if component2 in net1:
            return True, None # The components are directly connected
        if mode == 'direct':
            return False, None
        
        # 网络2
        net2 = self.net_by_component.get(component2, set([component2]))

        # 可用测试夹具
        possible_test_fixtures = []

        # port1 表示端口1，port2 表示端口2
        for port1, port2 in itertools.product(net1, net2):
            if (isinstance(port1, TeensyGpio) and isinstance(port2, TeensyGpio) and port1.parent == port2.parent):
                possible_test_fixtures.append(TeensyForwardingFixture(port1.parent, port1, port2))
        
        if not len(possible_test_fixtures):
            return False, None # no forwarding is possible between the two components
        else:
            return True, TestFixture.any_of(*possible_test_fixtures)

    # 检查连接，components 表示组件，mode 表示模式
    def check_connections(self, components: list, mode: str = 'indirect'):
        # 测试夹具
        tfs = []
        # component1 表示组件1，component2 表示组件2
        for component1, component2 in components:
            # is_connected 表示是否已连接，tf 表示夹具
            is_connected, tf = self.check_connection(component1, component2, mode)
            if not is_connected:
                return False, None
            tfs.append(tf)
        return True, TestFixture.all_of(*tfs)


    # 获取组件，t 表示待筛选的组件类型或测试条目
    def get_components(self, t: type):
        """Returns a tuple (name, component) for all components that are of the specified type"""
        # 组件
        return (comp for comp in self.names_by_component.keys() if isinstance(comp, t))
    
    # 获取组件名称，component 表示组件
    def get_component_name(self, component: Component):
        #if isinstance(component, ProxiedComponent):
        #    return self.names_by_component[component.impl]
        #else:
            return self.names_by_component[component]

    # 获取直接已连接组件，component 表示组件
    def get_directly_connected_components(self, component: Union[str, Component]):
        """
        Returns all components that are directly connected to the specified
        component, excluding the specified component itself.
        """
        if isinstance(component, str):
            # 组件
            component = self.components_by_name[component]
        # 操作结果
        result = self.net_by_component.get(component, set([component]))
        # 夹具或组件集合中的当前项
        return [c for c in result if (c != component)]

    # 获取已连接组件，src 表示来源，comp_type 表示组件类型
    def get_connected_components(self, src: Union[dict, Tuple[Union[Component, str], bool]], comp_type: type = None):
        """
        Returns all components that are either directly or indirectly (through a
        Teensy) connected to the specified component(s).

        component: Either:
            - A component object.
            - A component name given as string.
            - A tuple of the form (comp, dir) where comp is a component object
              or name and dir specifies the data direction.
              The direction is required if routing through a Teensy should be
              considered.
            - A dict {sumcomponent: val} where subcomponent is a string
              such as 'tx' or 'rx' and val is of one of the forms described above.
        
        A type can be specified to filter the connected components.
        """

        # 候选项
        candidates = self.get_components(comp_type)

        if isinstance(src, dict):
            # 候选项
            for candidate in candidates:
                # 子组件
                subcomponents = dict(candidate.get_subcomponents())

                if len(set(src.keys()) - set(subcomponents.keys())):
                    continue # candidate doesn't have all of the requested ports

                # 测试夹具
                test_fixtures = []
                # name 表示名称，subsrc 表示子信号源
                for name, subsrc in src.items():
                    # 源端口
                    srcport, direction = subsrc if isinstance(subsrc, tuple) else (subsrc, False)
                    is_connected, test_fixture = (self.check_connection(srcport, subcomponents[name]) if direction else
                                                  self.check_connection(subcomponents[name], srcport))
                    if not is_connected:
                        break
                    test_fixtures.append(test_fixture)


                if len(test_fixtures) < len(src.items()):
                    continue # not all of the ports are connected to the candidate's ports
                
                yield candidate, TestFixture.all_of(*test_fixtures)

        else:
            # src 表示来源，direction 表示方向
            src, direction = src if isinstance(src, tuple) else (src, False)
            assert(isinstance(src, Component))
            for candidate in candidates:
                # is_connected 表示是否已连接，test_fixture 表示测试测试夹具
                is_connected, test_fixture = (self.check_connection(src, candidate) if direction else
                                              self.check_connection(candidate, src))
                if is_connected:
                    yield candidate, test_fixture

# Helper functions ------------------------------------------------------------#

# 请求状态，axis_ctx 表示被测轴的访问上下文，state 表示状态，expect_success 表示期望成功标志
def request_state(axis_ctx: ODriveAxisComponent, state, expect_success=True):
    axis_ctx.handle.requested_state = state
    time.sleep(0.001)
    if expect_success:
        test_assert_eq(axis_ctx.handle.current_state, state)
    else:
        test_assert_eq(axis_ctx.handle.current_state, AXIS_STATE_IDLE)
        test_assert_eq(axis_ctx.handle.error, AXIS_ERROR_INVALID_STATE)
        axis_ctx.handle.error = AXIS_ERROR_NONE # reset error

# 测试断言无错误，axis_ctx 表示被测轴的访问上下文
def test_assert_no_error(axis_ctx: ODriveAxisComponent):
    # 任一错误
    any_error = (axis_ctx.handle.motor.error |
                 axis_ctx.handle.encoder.error |
                 #axis_ctx.handle.sensorless_estimator.error | # TODO: reenable
                 axis_ctx.handle.error) != 0 # TODO: this is not the complete list of components

    if any_error:
        # 各行
        lines = []
        odrive.utils.dump_errors(axis_ctx.parent.handle, printfunc = lines.append)
        raise TestFailed("\n".join(lines))

# 运行命令行，command_line 表示命令行，logger 表示日志记录器，env 表示环境，timeout 表示超时
def run_shell(command_line, logger, env=None, timeout=None):
    """
    Runs a shell command in the current directory
    """
    import shlex
    import subprocess
    logger.debug("invoke: " + str(command_line))
    if isinstance(command_line, list):
        # 命令
        cmd = command_line
    else:
        cmd = shlex.split(command_line)
    # 操作结果
    result = subprocess.run(cmd, timeout=timeout,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        env=env)
    if result.returncode != 0:
        logger.error(result.stdout.decode(sys.stdout.encoding))
        raise TestFailed("command {} failed".format(command_line))


# 渲染HTML摘要，status 表示状态，test_results 表示测试结果集，output_file 表示输出文件
def render_html_summary(status, test_results, output_file):
    import jinja2
    # 打开的文件对象
    with open(os.path.join(os.path.dirname(__file__), "results.html.j2")) as fp:
        # 环境
        env = jinja2.Environment()
        # x 表示当前待求值的样本或结果项，res 表示结果
        env.filters['passes'] = lambda x: [res for res in x if res == True]
        # x 表示当前待求值的样本或结果项，res 表示结果
        env.filters['fails'] = lambda x: [res for res in x if res != True]
        # 模板
        template = env.from_string(fp.read())
    # 渲染后的HTML文档
    html = template.render(
        status=status,
        date=datetime.datetime.utcnow(),
        test_results=test_results
    )
    with open(output_file, 'w') as fp:
        fp.write(html)

# 是否可行，params 表示参数，test_fixtures 表示测试夹具
def is_feasible(params, test_fixtures):
    """
    Checks if the specified parameter and test fixture combination is feasible.
    A combination is feasible if none of the test fixture resources appear in 
    the parameters and if all of the exclusive-use test fixture resources are
    only used by one test fixture.
    """
    # 独占夹具资源
    exclusive_tf_resources = []
    # 共享夹具资源
    shared_tf_resources = set()
    # r 表示测试夹具所需的资源，ex 表示此资源是否要求独占访问，tf 表示夹具
    for r, ex in [(r, ex) for tf in test_fixtures if not tf is None for r, ex in tf.get_resources() if not r is None]:
        if ex:
            exclusive_tf_resources.append(r)
        else:
            shared_tf_resources.add(r)
    if len(exclusive_tf_resources + list(shared_tf_resources)) > len(set(exclusive_tf_resources).union(shared_tf_resources)):
        return False # At least one exclusive-use resource is used twice in the test fixtures
    if len(set(exclusive_tf_resources).union(shared_tf_resources).intersection(params)):
        return False # At least one test fixture resource appears in the params too
    if len(shared_tf_resources.intersection(params)):
        return False # At least one test fixture resource appears in the params too
    return True

# 运行，tests 表示测试
def run(tests):
    # 测试结果集
    test_results = []

    if not isinstance(tests, list):
        # 测试
        tests = [tests]

    # 测试
    for test in tests:
        # The result of get_test_cases must be a generator or a list of which
        # each item is one of the following:
        #  - A tuple, each element of which is to be passed as an argument to
        #    the run_test() function, except the last argument. The last
        #    argument must be a TestFixture object.
        #  - An AnyTestCase object. In this case, each of the alternatives in
        #    the test case must follow the tuple form described above.
        #
        # All of the provided test-cases are executed. If none is provided,
        # a warning is reported. A warning is also reported if for a particular
        # test case no alternative is feasible (e.g. because there are component
        # conflicts).

        logger.debug("loading...")
        # 测试用例
        test_cases = list(test.get_test_cases(testrig))
        # 测试名称
        test_name = type(test).__name__
        # 测试用例结果集
        test_case_results = []
        test_results.append((test_name, test_case_results))

        if len(test_cases) == 0:
            logger.warn(f'no test cases are available to conduct the test {test_name}')
            continue
        
        # 测试用例
        for test_case in test_cases:
            # Flatten all test case options and test fixture options into a list of candidates
            # 候选项
            candidates = []
            # 候选项
            for candidate in test_case.alternatives if isinstance(test_case, AnyTestCase) else [test_case]:
                # 测试测试夹具
                test_fixture = candidate[-1]
                assert(isinstance(test_fixture, TestFixture) or test_fixture is None)
                if isinstance(test_fixture, CompositeTestFixture):
                    candidates += [tuple(candidate[:-1]) + (tf,) for tf in test_fixture._subfixtures]
                else:
                    candidates.append(tuple(candidate[:-1]) + (([] if test_fixture is None else [test_fixture]),))

            # Select the first candidate that is feasible
            # 参数
            params, test_fixture = (None, None)
            for candidate in candidates:
                if is_feasible(candidate[:-1], candidate[-1]):
                    params, test_fixture = (candidate[:-1], candidate[-1])
                    break

            if params is None:
                logger.warn(f'I found a {type(test).__name__} test case with {len(candidates)} possible parameter combination candidates but none of them is feasible.')
                continue

            logger.notify('* preparing {} with {}...'.format(type(test).__name__,
                    # 本次测试使用的参数
                    [(testrig.get_component_name(p) if isinstance(p, Component) else str(p)) for p in params]))

            # Prepare all components
            # TODO: less hardcoded priority assignment

            # Teensy板列表
            teensies = set()
            # 参数
            for param in params:
                #if isinstance(param, ProxiedComponent):
                #    continue
                if hasattr(param, 'prepare'):
                    param.prepare(logger)
            
            teensies = set()
            # 夹具
            for tf in test_fixture:
                if isinstance(tf, ClosedLoopControlFixture):
                    continue
                tf.prepare(logger)
                if isinstance(tf, TeensyForwardingFixture):
                    teensies.add(tf.teensy)

            # Post-prepare step required if teensy-forwarding is involved
            # 测试台上的Teensy辅助控制板
            for teensy in teensies:
                teensy.commit_routing_config(logger)

            for tf in test_fixture:
                if not isinstance(tf, ClosedLoopControlFixture):
                    continue
                tf.prepare(logger)

            logger.notify('* running {} on {}...'.format(type(test).__name__,
                    [(testrig.get_component_name(p) if isinstance(p, Component) else str(p)) for p in params]))

            try:
                test.run_test(*params, logger)
                test_case_results.append(True)
            except Exception as ex:
                traceback.print_exc()
                test_case_results.append(ex)

            if args.html:
                render_html_summary('running...', test_results, args.html)

    if args.html:
        render_html_summary('finished', test_results, args.html)

    # passes 表示通过，t 表示待筛选的组件类型或测试条目，res 表示结果
    passes = [res for t in test_results for res in t[1] if res == True]
    # 失败
    fails = [res for t in test_results for res in t[1] if res != True]
    if len(fails):
        logger.error(f'{len(fails)} out of {len(fails) + len(passes)} test cases failed.')
    else:
        logger.success('All tests passed!')
    shutdown_token.set()

    return test_results

# Load test engine ------------------------------------------------------------#

# Parse arguments
# 解析器
parser = argparse.ArgumentParser(description='ODrive automated test tool\n')
parser.add_argument("--ignore", metavar='DEVICE', action='store', nargs='+',
                    help="Ignore (disable) one or more components of the test rig")
                    # TODO: implement
parser.add_argument("--test-rig-yaml", type=argparse.FileType('r'),
                    help="Test rig YAML file. Can be omitted if the environment variable ODRIVE_TEST_RIG_NAME is set.")
parser.add_argument("--setup-host", action='store_true', default=False,
                    help="configure operating system functions such as GPIOs (requires root)")
parser.add_argument("--all", action='store_true', default=False,
                    help="Run all tests in the test runner's directory")
parser.add_argument("--html", type=str,
                    help="If provided, the an HTML summary is written to the specified file.")
parser.set_defaults(ignore=[])

# 参数
args = parser.parse_args()

if args.test_rig_yaml is None:
    # 测试测试台名称
    test_rig_name = os.environ.get('ODRIVE_TEST_RIG_NAME', '')
    if test_rig_name == '':
        print("You must either provide a --test-rig-yaml argument or set the environment variable ODRIVE_TEST_RIG_NAME.")
        sys.exit(1)
    # 对象或文件的访问路径
    path = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.realpath(__file__)))), test_rig_name + '.yaml')
    args.test_rig_yaml = open(path, 'r')
    


# Load objects
# 测试测试台YAML
test_rig_yaml = yaml.load(args.test_rig_yaml, Loader=yaml.BaseLoader)
# 日志记录器
logger = Logger()

# 测试台
testrig = TestRig(test_rig_yaml, logger)
# 关闭令牌
shutdown_token = fibre.Event()

if args.setup_host:
    # 本次操作使用的GPIO引脚
    for gpio in testrig.get_components(LinuxGpioComponent):
        # 编号
        num = gpio.num
        logger.debug('exporting GPIO ' + str(num) + ' to user space...')
        if not os.path.isdir("/sys/class/gpio/gpio{}".format(num)):
            # 打开的文件对象
            with open("/sys/class/gpio/export", "w") as fp:
                fp.write(str(num))
        os.chmod("/sys/class/gpio/gpio{}/value".format(num), stat.S_IRWXU | stat.S_IRWXG | stat.S_IRWXO)
        os.chmod("/sys/class/gpio/gpio{}/direction".format(num), stat.S_IRWXU | stat.S_IRWXG | stat.S_IRWXO)

    # 端口
    for port in testrig.get_components(SerialPortComponent):
        logger.debug('changing permissions on ' + port.yaml['port'] + '...')
        os.chmod(port.yaml['port'], stat.S_IRWXU | stat.S_IRWXG | stat.S_IRWXO)

    if len(list(testrig.get_components(TeensyComponent))):
        # This breaks the annoying teensy loader that shows up on every compile
        logger.debug('modifying teensyduino installation...')
        if not os.path.isfile('/usr/share/arduino/hardware/tools/teensy_post_compile_old'):
            os.rename('/usr/share/arduino/hardware/tools/teensy_post_compile', '/usr/share/arduino/hardware/tools/teensy_post_compile_old')
        # 用来定位Teensy工具的脚本文件
        with open('/usr/share/arduino/hardware/tools/teensy_post_compile', 'w') as scr:
            scr.write('#!/usr/bin/env bash\n')
            scr.write('if [ "$ARDUINO_COMPILE_DESTINATION" != "" ]; then\n')
            scr.write('  cp -r ${2#-path=}/*.ino.hex ${ARDUINO_COMPILE_DESTINATION}\n')
            scr.write('fi\n')
        os.chmod('/usr/share/arduino/hardware/tools/teensy_post_compile', stat.S_IRWXU | stat.S_IRGRP | stat.S_IXGRP | stat.S_IROTH | stat.S_IXOTH)

    # Bring up CAN interface(s)
    # 接口
    for intf in testrig.get_components(CanInterfaceComponent):
        # 名称
        name = intf.yaml['interface']
        path = intf.yaml.get('path', None)
        logger.debug('bringing up {}...'.format(name))
        run_shell('ip link set dev {} down'.format(name), logger)
        if not path is None:
            run_shell(f'slcand -o -c -s5 \'{path}\' {name}', logger)
        else:
            run_shell('ip link set dev {} type can bitrate 250000'.format(name), logger)
            run_shell('ip link set dev {} type can loopback off'.format(name), logger)
        run_shell('ip link set dev {} up'.format(name), logger)


if __name__ == '__main__':
    # 测试脚本
    test_scripts = []
    # 测试
    tests = []

    if args.all:
        # 文件
        test_scripts = [file for file in os.listdir(os.path.dirname(__file__))
                        if file.lower().endswith("_test.py")]

    # 脚本
    for script in test_scripts:
        import importlib.util
        # 描述
        spec = importlib.util.spec_from_file_location("test_module", script)
        # 测试模块
        test_module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(test_module)
        if not hasattr(test_module, 'tests') or not isinstance(test_module.tests, list):
            logger.error(f"{script} does not have a list named `tests`")
        tests += test_module.tests
    
    logger.notify(f"found {len(tests)} tests in {len(test_scripts)} modules")
    if any(tests):
        # 测试结果集
        test_results = test_module.test_runner.run(tests)

