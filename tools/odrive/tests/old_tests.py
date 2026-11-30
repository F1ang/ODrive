from __future__ import print_function
import subprocess
import shlex
import math
import time
import sys
import threading
import fibre
import odrive
from odrive.enums import *
import odrive.utils
import numpy as np

import functools
# 打印
print = functools.partial(print, flush=True)

import abc
# 定义抽象基类时使用的基类
ABC = abc.ABC


class PreconditionsNotMet(Exception):
    pass


class AxisTestContext():
    # 初始化实例，name 表示名称，yaml 表示从YAML读入的配置数据，odrv_ctx 表示被测设备的访问上下文
    def __init__(self, name: str, yaml: dict, odrv_ctx: ODriveTestContext):
        # 句柄
        self.handle = None
        # 从YAML读入的配置数据
        self.yaml = yaml
        # 名称
        self.name = name
        # 锁
        self.lock = threading.Lock()
        # 被测设备的访问上下文
        self.odrv_ctx = odrv_ctx

# 获取错误，axis_ctx 表示被测轴的访问上下文
def get_errors(axis_ctx: AxisTestContext):
    # 错误
    errors = []
    if axis_ctx.handle.motor.error != 0:
        errors.append("motor failed with error 0x{:04X}".format(axis_ctx.handle.motor.error))
    if axis_ctx.handle.encoder.error != 0:
        errors.append("encoder failed with error 0x{:04X}".format(axis_ctx.handle.encoder.error))
    if axis_ctx.handle.sensorless_estimator.error != 0:
        errors.append("sensorless_estimator failed with error 0x{:04X}".format(axis_ctx.handle.sensorless_estimator.error))
    if axis_ctx.handle.error != 0:
        errors.append("axis failed with error 0x{:04X}".format(axis_ctx.handle.error))
    elif len(errors) > 0:
        errors.append("and by the way: axis reports no error even though there is one")
    return errors

# 导出错误，axis_ctx 表示被测轴的访问上下文，logger 表示日志记录器
def dump_errors(axis_ctx: AxisTestContext, logger):
    # 错误
    errors = get_errors(axis_ctx)
    if len(errors):
        logger.error("errors on " + axis_ctx.name)
        # 错误
        for error in errors:
            logger.error(error)

# 清除已记录的故障，axis_ctx 表示被测轴的访问上下文
def clear_errors(axis_ctx: AxisTestContext):
    axis_ctx.handle.error = 0
    axis_ctx.handle.encoder.error = 0
    axis_ctx.handle.motor.error = 0
    axis_ctx.handle.sensorless_estimator.error = 0

# 测试断言无错误，axis_ctx 表示被测轴的访问上下文
def test_assert_no_error(axis_ctx: AxisTestContext):
    # 错误
    errors = get_errors(axis_ctx)
    if len(errors) > 0:
        raise TestFailed("\n".join(errors))

# 运行，command_line 表示命令行，logger 表示日志记录器，timeout 表示超时
def run(command_line, logger, timeout=None):
    """
    Runs a shell command in the current directory
    """
    logger.debug("invoke: " + command_line)
    # 命令
    cmd = shlex.split(command_line)
    # 操作结果
    result = subprocess.run(cmd, timeout=timeout,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT)
    if result.returncode != 0:
        logger.error(result.stdout.decode(sys.stdout.encoding))
        raise TestFailed("command {} failed".format(command_line))

# 请求状态，axis_ctx 表示被测轴的访问上下文，state 表示状态，expect_success 表示期望成功标志
def request_state(axis_ctx: AxisTestContext, state, expect_success=True):
    axis_ctx.handle.requested_state = state
    time.sleep(0.001)
    if expect_success:
        test_assert_eq(axis_ctx.handle.current_state, state)
    else:
        test_assert_eq(axis_ctx.handle.current_state, AXIS_STATE_IDLE)
        test_assert_eq(axis_ctx.handle.error, AXIS_ERROR_INVALID_STATE)
        axis_ctx.handle.error = AXIS_ERROR_NONE # reset error

# 设置限值，axis_ctx 表示被测轴的访问上下文，logger 表示日志记录器，vel_limit 表示速度上限
# current_limit 表示电流限值
def set_limits(axis_ctx: AxisTestContext, logger, vel_limit=20000, current_limit=10):
    """
    Sets the velocity and current limits for the axis, subject to the following constraints:
      - the arguments given to this function are not exceeded
      - max motor current is not exceeded
      - max brake resistor power divided by two is not exceeded (here velocity takes precedence over current)
    """
    # 最大每分钟转数
    max_rpm = vel_limit / axis_ctx.yaml['encoder-cpr'] * 60
    # 最大电动势电压
    max_emf_voltage = max_rpm / axis_ctx.yaml['motor-kv']
    # 最大制动功率
    max_brake_power = axis_ctx.odrv_ctx.yaml['max-brake-power'] / 2 * 0.8 # 20% safety margin
    # 最大电机电流
    max_motor_current = max_brake_power / max_emf_voltage
    logger.debug("velocity limit = {} => V_emf = {:.3}V, I_lim = {:.3}A".format(vel_limit, max_emf_voltage, max_motor_current))

    # Bound current limit based on the motor's current limit and the brake resistor current limit
    # 电流限值
    current_limit = min(current_limit, axis_ctx.yaml['motor-max-current'], max_motor_current)
    # TODO: set as an atomic operation
    axis_ctx.handle.motor.config.current_lim = current_limit
    axis_ctx.handle.controller.config.vel_limit = vel_limit

# 获取最大每分钟转数，axis_ctx 表示被测轴的访问上下文
def get_max_rpm(axis_ctx: AxisTestContext):

    # Calculate theoretical max velocity in rpm based on the nominal
    # V_bus and motor KV rating.
    # The KV-rating assumes square-waves on the motor phases (hexagonal space vector trajectory)
    # whereas the ODrive modulates the space vector around a circular trajectory.
    # See Fig 4.28 here: http://krex.k-state.edu/dspace/bitstream/handle/2097/1507/JamesMevey2009.pdf
    # 有效总线电压
    effective_bus_voltage = axis_ctx.odrv_ctx.yaml['vbus-voltage']
    effective_bus_voltage *= (2/math.sqrt(3)) / (4/math.pi) # roughtly 90%
    # The ODrive only goes to 80% modulation depth in order to save some time for the ADC measurements.
    # See FOC_current in motor.cpp.
    effective_bus_voltage *= 0.8

    # If we are using a higher bus voltage than rated: use rated voltage,
    # since that is an effective speed rating of the motor
    # 电压对应速度
    voltage_for_speed = min(effective_bus_voltage, axis_ctx.yaml['motor-max-voltage'])
    # 基准速度每分钟转数
    base_speed_rpm = voltage_for_speed * axis_ctx.yaml['motor-kv']

    #but don't go over encoder max rpm
    # 额定每分钟转数
    rated_rpm = min(base_speed_rpm, axis_ctx.yaml['encoder-max-rpm'])
    return rated_rpm

# 获取无传感器速度，axis_ctx 表示被测轴的访问上下文，vel 表示速度
def get_sensorless_vel(axis_ctx: AxisTestContext, vel):
    return vel * 2 * math.pi / axis_ctx.yaml['encoder-cpr'] * axis_ctx.yaml['motor-pole-pairs']

class ODriveTest(ABC):
    """
    Tests inheriting from this class get full ownership of the ODrive
    being tested. However no guarantees are made for the mechanical
    state of the axes.
    The test can demand exclusive run time which means that the host will
    not run any other test at the same time. This can be used if the test
    invokes a command that's so lame that it can't run twice concurrently.
    """
    # 初始化实例，exclusive 表示独占
    def __init__(self, exclusive=False):
        # 独占
        self._exclusive = exclusive
    # 检查运行测试所需的前置条件，odrv_ctx 表示被测设备的访问上下文，logger 表示日志记录器
    def check_preconditions(self, odrv_ctx: ODriveTestContext, logger):
        pass
    @abc.abstractmethod
    # 执行当前测试用例，odrv_ctx 表示被测设备的访问上下文，logger 表示日志记录器
    def run_test(self, odrv_ctx: ODriveTestContext, logger):
        pass

class AxisTest(ABC):
    """
    Tests inheriting from this class get ownership of one axis of
    an ODrive. If the axis is mechanically coupled to another
    axis, the other axis is guaranteed to be disabled (high impedance)
    during this test.
    """
    # 检查运行测试所需的前置条件，axis_ctx 表示被测轴的访问上下文，logger 表示日志记录器
    def check_preconditions(self, axis_ctx: AxisTestContext, logger):
        test_assert_no_error(axis_ctx)
        test_assert_eq(axis_ctx.handle.current_state, AXIS_STATE_IDLE)
        if (abs(axis_ctx.handle.encoder.vel_estimate) > 100):
            logger.warn("axis still in motion, delaying 2 sec...")
            time.sleep(2)
        test_assert_eq(axis_ctx.handle.encoder.vel_estimate, 0, range=500)
        test_assert_eq(axis_ctx.odrv_ctx.handle.config.dc_bus_undervoltage_trip_level, axis_ctx.odrv_ctx.yaml['vbus-voltage'] * 0.85, accuracy=0.001)
        test_assert_eq(axis_ctx.odrv_ctx.handle.config.dc_bus_overvoltage_trip_level, axis_ctx.odrv_ctx.yaml['vbus-voltage'] * 1.08, accuracy=0.001)
        #test_assert_eq(axis_ctx.odrv_ctx.handle.config.dc_bus_undervoltage_trip_level, axis_ctx.odrv_ctx.yaml['vbus-voltage'] * 0.96, accuracy=0.001)
        #test_assert_eq(axis_ctx.odrv_ctx.handle.config.dc_bus_overvoltage_trip_level, axis_ctx.odrv_ctx.yaml['vbus-voltage'] * 1.04, accuracy=0.001)

    @abc.abstractmethod
    # 执行当前测试用例，axis_ctx 表示被测轴的访问上下文，logger 表示日志记录器
    def run_test(self, axis_ctx: AxisTestContext, logger):
        pass

class DualAxisTest(ABC):
    """
    Tests using this scope get ownership of two axes that are mechanically
    coupled.
    """
    # 检查运行测试所需的前置条件，axis0_ctx 表示轴0的测试上下文，axis1_ctx 表示轴1的测试上下文
    # logger 表示日志记录器
    def check_preconditions(self, axis0_ctx: AxisTestContext, axis1_ctx: AxisTestContext, logger):
        test_assert_no_error(axis0_ctx)
        test_assert_no_error(axis1_ctx)
        test_assert_eq(axis0_ctx.handle.current_state, AXIS_STATE_IDLE)
        test_assert_eq(axis1_ctx.handle.current_state, AXIS_STATE_IDLE)
        if (abs(axis0_ctx.handle.encoder.vel_estimate) > 100) or (abs(axis1_ctx.handle.encoder.vel_estimate) > 100):
            logger.warn("some axis still in motion, delaying 2 sec...")
            time.sleep(2)
        test_assert_eq(axis0_ctx.handle.encoder.vel_estimate, 0, range=500)
        test_assert_eq(axis1_ctx.handle.encoder.vel_estimate, 0, range=500)

    @abc.abstractmethod
    # 执行当前测试用例，axis0_ctx 表示轴0的测试上下文，axis1_ctx 表示轴1的测试上下文，logger 表示日志记录器
    def run_test(self, axis0_ctx: AxisTestContext, axis1_ctx: AxisTestContext, logger):
        pass

class TestDiscoverAndGotoIdle(ODriveTest):
    # 执行当前测试用例，odrv_ctx 表示被测设备的访问上下文，logger 表示日志记录器
    def run_test(self, odrv_ctx: ODriveTestContext, logger):
        odrv_ctx.rediscover()
        clear_errors(odrv_ctx.axes[0])
        clear_errors(odrv_ctx.axes[1])
        request_state(odrv_ctx.axes[0], AXIS_STATE_IDLE)
        request_state(odrv_ctx.axes[1], AXIS_STATE_IDLE)

class TestFlashAndErase(ODriveTest):
    # 初始化实例
    def __init__(self):
        ODriveTest.__init__(self, exclusive=True)
    # 执行当前测试用例，odrv_ctx 表示被测设备的访问上下文，logger 表示日志记录器
    def run_test(self, odrv_ctx: ODriveTestContext, logger):
        # Set board-version and compile
        # Tup配置
        with open("tup.config", mode="w") as tup_config:
            tup_config.write("CONFIG_STRICT=true\n")
            tup_config.write("CONFIG_BOARD_VERSION={}\n".format(odrv_ctx.yaml['board-version']))
        #exit(1)
        run("make", logger, timeout=10)
        run("make flash PROGRAMMER='" + odrv_ctx.yaml['programmer'] + "'", logger, timeout=20)
        # FIXME: device does not reboot correctly after erasing config this way
        #run("make erase_config PROGRAMMER='" + test_rig.programmer + "'", timeout=10)

        logger.debug("waiting for ODrive...")
        odrv_ctx.rediscover()
        # ensure the correct odrive is returned
        test_assert_eq(format(odrv_ctx.handle.serial_number, 'x').upper(), odrv_ctx.yaml['serial-number'])

        # erase configuration and reboot
        logger.debug("erasing old configuration...")
        odrv_ctx.handle.erase_configuration()
        #time.sleep(0.1)
        try:
            # FIXME: sometimes the device does not reappear after this ("no response - probably incompatible")
            # this is a firmware issue since it persists when unplugging/replugging
            # but goes away when power cycling the device
            odrv_ctx.handle.reboot()
        except fibre.ObjectLostError:
            pass # this is expected
        time.sleep(0.5)

class TestSetup(ODriveTest):
    """
    Preconditions: ODrive is unconfigured and just rebooted
    """
    # 执行当前测试用例，odrv_ctx 表示被测设备的访问上下文，logger 表示日志记录器
    def run_test(self, odrv_ctx: ODriveTestContext, logger):
        odrv_ctx.rediscover()

        # initial protocol tests and setup
        logger.debug("setting up ODrive...")
        odrv_ctx.handle.config.enable_uart = True
        test_assert_eq(odrv_ctx.handle.config.enable_uart, True)
        odrv_ctx.handle.config.enable_uart = False
        test_assert_eq(odrv_ctx.handle.config.enable_uart, False)
        odrv_ctx.handle.config.brake_resistance = 1.0
        test_assert_eq(odrv_ctx.handle.config.brake_resistance, 1.0)
        odrv_ctx.handle.config.brake_resistance = odrv_ctx.yaml['brake-resistance']
        test_assert_eq(odrv_ctx.handle.config.brake_resistance, odrv_ctx.yaml['brake-resistance'], accuracy=0.01)
        odrv_ctx.handle.config.dc_bus_undervoltage_trip_level = odrv_ctx.yaml['vbus-voltage'] * 0.85
        odrv_ctx.handle.config.dc_bus_overvoltage_trip_level = odrv_ctx.yaml['vbus-voltage'] * 1.08
        test_assert_eq(odrv_ctx.handle.config.dc_bus_undervoltage_trip_level, odrv_ctx.yaml['vbus-voltage'] * 0.85, accuracy=0.001)
        test_assert_eq(odrv_ctx.handle.config.dc_bus_overvoltage_trip_level, odrv_ctx.yaml['vbus-voltage'] * 1.08, accuracy=0.001)

        # firmware has 1500ms startup delay
        time.sleep(2)

        logger.debug("ensure we're in idle state")
        test_assert_eq(odrv_ctx.handle.axis0.current_state, AXIS_STATE_IDLE)
        test_assert_eq(odrv_ctx.handle.axis1.current_state, AXIS_STATE_IDLE)

class TestMotorCalibration(AxisTest):
    """
    Tests motor calibration.
    The calibration results are compared against well known test rig values.
    Preconditions: The motor must be uncalibrated.
    Postconditions: The motor will be calibrated after this test.
    """
    # 检查运行测试所需的前置条件，axis_ctx 表示被测轴的访问上下文，logger 表示日志记录器
    def check_preconditions(self, axis_ctx: AxisTestContext, logger):
        super(TestMotorCalibration, self).check_preconditions(axis_ctx, logger)
        test_assert_eq(axis_ctx.handle.motor.is_calibrated, False)

    # 执行当前测试用例，axis_ctx 表示被测轴的访问上下文，logger 表示日志记录器
    def run_test(self, axis_ctx: AxisTestContext, logger):
        logger.debug("try to enter closed loop control (should be rejected)")
        request_state(axis_ctx, AXIS_STATE_CLOSED_LOOP_CONTROL, expect_success=False)

        logger.debug("try to start encoder index search (should be rejected)")
        request_state(axis_ctx, AXIS_STATE_ENCODER_INDEX_SEARCH, expect_success=False)

        logger.debug("try to start encoder offset calibration (should be rejected)")
        request_state(axis_ctx, AXIS_STATE_ENCODER_OFFSET_CALIBRATION, expect_success=False)

        logger.debug("motor calibration (takes about 4.5 seconds)")
        axis_ctx.handle.motor.config.pole_pairs = axis_ctx.yaml['motor-pole-pairs']
        request_state(axis_ctx, AXIS_STATE_MOTOR_CALIBRATION)
        time.sleep(6)
        test_assert_eq(axis_ctx.handle.current_state, AXIS_STATE_IDLE)
        test_assert_no_error(axis_ctx)
        test_assert_eq(axis_ctx.handle.motor.config.phase_resistance, axis_ctx.yaml['motor-phase-resistance'], accuracy=0.2)
        test_assert_eq(axis_ctx.handle.motor.config.phase_inductance, axis_ctx.yaml['motor-phase-inductance'], accuracy=0.5)
        axis_ctx.handle.motor.config.pre_calibrated = True

class TestEncoderOffsetCalibration(AxisTest):
    """
    Tests encoder offset calibration.
    Preconditions: The encoder must be non-ready.
    Postconditions: The encoder will be ready after this test.
    """
    # 初始化实例，pass_if_ready 为passif就绪
    def __init__(self, pass_if_ready=False):
        AxisTest.__init__(self)
        # passif就绪
        self._pass_if_ready = pass_if_ready

    # 检查运行测试所需的前置条件，axis_ctx 表示被测轴的访问上下文，logger 表示日志记录器
    def check_preconditions(self, axis_ctx: AxisTestContext, logger):
        super(TestEncoderOffsetCalibration, self).check_preconditions(axis_ctx, logger)
        if not self._pass_if_ready:
            test_assert_eq(axis_ctx.handle.encoder.is_ready, False)

    # 执行当前测试用例，axis_ctx 表示被测轴的访问上下文，logger 表示日志记录器
    def run_test(self, axis_ctx: AxisTestContext, logger):
        if (self._pass_if_ready and axis_ctx.handle.encoder.is_ready):
            logger.debug("encoder already ready, skipping this test")
            return

        logger.debug("try to enter closed loop control (should be rejected)")
        request_state(axis_ctx, AXIS_STATE_CLOSED_LOOP_CONTROL, expect_success=False)

        logger.debug("encoder offset calibration (takes about 9.5 seconds)")
        axis_ctx.handle.encoder.config.cpr = axis_ctx.yaml['encoder-cpr'] # TODO: test setting a wrong CPR
        request_state(axis_ctx, AXIS_STATE_ENCODER_OFFSET_CALIBRATION)
        # TODO: ensure the encoder calibration doesn't do crap
        time.sleep(11)
        test_assert_eq(axis_ctx.handle.current_state, AXIS_STATE_IDLE)
        test_assert_no_error(axis_ctx)
        test_assert_eq(axis_ctx.handle.motor.config.direction, axis_ctx.yaml['motor-direction'])
        axis_ctx.handle.encoder.config.pre_calibrated = True

class TestClosedLoopControl(AxisTest):
    """
    Tests closed loop position control and velocity control
    and verifies that the sensorless estimator works
    Precondition: The axis is calibrated and ready for closed loop control
    """
    # 检查运行测试所需的前置条件，axis_ctx 表示被测轴的访问上下文，logger 表示日志记录器
    def check_preconditions(self, axis_ctx: AxisTestContext, logger):
        super(TestClosedLoopControl, self).check_preconditions(axis_ctx, logger)
        test_assert_eq(axis_ctx.handle.motor.is_calibrated, True)
        test_assert_eq(axis_ctx.handle.encoder.is_ready, True)

    # 执行当前测试用例，axis_ctx 表示被测轴的访问上下文，logger 表示日志记录器
    def run_test(self, axis_ctx: AxisTestContext, logger):
        logger.debug("closed loop control: test tiny position changes")
        axis_ctx.handle.requested_state = AXIS_STATE_CLOSED_LOOP_CONTROL
        time.sleep(0.001)
        test_assert_eq(axis_ctx.handle.current_state, AXIS_STATE_CLOSED_LOOP_CONTROL)
        time.sleep(0.1) # give the PLL some time to settle
        # 初始位置
        init_pos = axis_ctx.handle.encoder.pos_estimate
        axis_ctx.handle.controller.set_pos_setpoint(init_pos+1000, 0, 0)
        time.sleep(0.5)
        test_assert_eq(axis_ctx.handle.encoder.pos_estimate, init_pos+1000, range=200)
        axis_ctx.handle.controller.set_pos_setpoint(init_pos-1000, 0, 0)
        time.sleep(0.5)
        test_assert_eq(axis_ctx.handle.encoder.pos_estimate, init_pos-1000, range=400)

        logger.debug("closed loop control: test vel_limit")
        axis_ctx.handle.controller.set_pos_setpoint(50000, 0, 0)
        axis_ctx.handle.controller.config.vel_limit = 40000
        time.sleep(0.3)
        test_assert_eq(axis_ctx.handle.encoder.vel_estimate, 40000, range=4000)
        # 预期无传感器估计
        expected_sensorless_estimation = 40000 * 2 * math.pi / axis_ctx.yaml['encoder-cpr'] * axis_ctx.yaml['motor-pole-pairs']
        test_assert_eq(axis_ctx.handle.sensorless_estimator.vel_estimate, expected_sensorless_estimation, range=50)
        time.sleep(3)
        test_assert_eq(axis_ctx.handle.encoder.vel_estimate, 0, range=1000)
        time.sleep(0.5)
        request_state(axis_ctx, AXIS_STATE_IDLE)

class TestHighVelocity(AxisTest):
    """
    Spins the motor up to it's max speed during a period of 10s.
    The commanded max speed is based on the motor's KV rating and nominal V_bus,
    however due to several factors the theoretical limit is about 72% of that.
    The test passes if the motor follows the commanded ramp closely up to 90% of
    the theoretical limit (and if no errors occur along the way).
    """
    # 初始化实例，override_current_limit 表示覆盖电流限值，load_current 表示加载电流，brake 表示制动
    def __init__(self, override_current_limit=None, load_current=0, brake=True):
        """
        param override_current_limit: If None, the test selects a current limit that is guaranteed
                                      not to fry the brake resistor. If you override the limit, you're
                                      on your own.
        """
        # 覆盖电流限值
        self._override_current_limit = override_current_limit
        # 加载电流
        self._load_current = load_current
        # 制动
        self._brake = brake

    # 检查运行测试所需的前置条件，axis_ctx 表示被测轴的访问上下文，logger 表示日志记录器
    def check_preconditions(self, axis_ctx: AxisTestContext, logger):
        # time.sleep(2.5) #delay in case load needs time to stop moving
        super(TestHighVelocity, self).check_preconditions(axis_ctx, logger)
        test_assert_eq(axis_ctx.handle.motor.is_calibrated, True)
        test_assert_eq(axis_ctx.handle.encoder.is_ready, True)

    # 执行当前测试用例，axis_ctx 表示被测轴的访问上下文，logger 表示日志记录器
    def run_test(self, axis_ctx: AxisTestContext, logger):
        # 额定限值
        rated_limit = get_max_rpm(axis_ctx) / 60 * axis_ctx.yaml['encoder-cpr']
        # 预期限值
        expected_limit = rated_limit
        
        # TODO: remove the following two lines, but for now we want to stay away from the modulation depth limit
        expected_limit *= 0.6
        rated_limit = expected_limit

        # Add a 10% margin to account for 
        expected_limit *= 0.9

        logger.debug("rated max speed: {}, expected max speed: >= {}".format(rated_limit, expected_limit))
        #theoretical_limit = 100000
        
        # Set the current limit accordingly so we don't burn the brake resistor while slowing down
        if self._override_current_limit is None:
            set_limits(axis_ctx, logger, vel_limit=rated_limit, current_limit=50)
        else:
            axis_ctx.handle.motor.config.current_lim = self._override_current_limit
            axis_ctx.handle.controller.config.vel_limit = rated_limit
        axis_ctx.handle.controller.set_vel_setpoint(0, 0)
        request_state(axis_ctx, AXIS_STATE_CLOSED_LOOP_CONTROL)

        logger.debug("Drive current {}A, Load current {}A".format(axis_ctx.handle.motor.config.current_lim, self._load_current))

        # 斜坡上升时间
        ramp_up_time = 15.0
        # 最大实测值速度
        max_measured_vel = 0.0
        logger.debug("ramping to {} over {} s".format(rated_limit, ramp_up_time))
        # 取自 time.monotonic()
        t_0 = time.monotonic()
        # 上次打印
        last_print = t_0
        while True:
            # 比例
            ratio = (time.monotonic() - t_0) / ramp_up_time
            if ratio >= 1:
                break

            #TODO based on integrator gain and torque ramp rate
            # 预期斜坡滞后
            expected_ramp_lag = 1.0 * (rated_limit / ramp_up_time)
            # 预期滞后
            expected_lag = 0

            # While ramping up we want to remain within +-5% of the setpoint.
            # However we accept if we can only approach 80% of the theoretical limit.
            # 速度设定值
            vel_setpoint = ratio * rated_limit
            # 预期速度
            expected_velocity = max(vel_setpoint - expected_lag, 0)
            # 速度范围
            vel_range = max(0.05*expected_velocity, max(expected_lag+expected_ramp_lag, 2000))
            if expected_velocity - vel_range > expected_limit:
                vel_range = expected_velocity - expected_limit

            # set and measure velocity
            axis_ctx.handle.controller.set_vel_setpoint(vel_setpoint, 0)
            # 实测值速度
            measured_vel = axis_ctx.handle.encoder.vel_estimate
            max_measured_vel = max(measured_vel, max_measured_vel)
            test_assert_eq(measured_vel, expected_velocity, range=vel_range)
            test_assert_no_error(axis_ctx)

            # log progress
            if time.monotonic() - last_print > 1:
                last_print = time.monotonic()
                logger.debug("ramping up: commanded {}, expected {}, measured {} ".format(vel_setpoint, expected_velocity, measured_vel))

            time.sleep(0.001)

        logger.debug("reached top speed of {} counts/sec".format(max_measured_vel))

        if self._brake:
            axis_ctx.handle.controller.set_vel_setpoint(0, 0)
            time.sleep(0.5)
            # If the velocity integrator at work, it may now work against slowing down.
            test_assert_eq(axis_ctx.handle.encoder.vel_estimate, 0, range=rated_limit*0.3)
            # TODO: this is not a good bound, but the encoder float resolution results in a bad velocity estimate after this many turns
            time.sleep(0.5)
            test_assert_eq(axis_ctx.handle.encoder.vel_estimate, 0, range=2000)
            request_state(axis_ctx, AXIS_STATE_IDLE)
        test_assert_no_error(axis_ctx)


class TestHighVelocityInViscousFluid(DualAxisTest):
    """
    Runs TestHighVelocity on one motor while using the other motor as a load.
    The load is created by running velocity control with setpoint 0.
    """
    # 初始化实例，load_current 表示加载电流，driver_current 表示驱动电流
    def __init__(self, load_current=10, driver_current=20):
        # 加载电流
        self._load_current = load_current
        # 驱动电流
        self._driver_current = driver_current

    # 执行当前测试用例，axis0_ctx 表示轴0的测试上下文，axis1_ctx 表示轴1的测试上下文，logger 表示日志记录器
    def run_test(self, axis0_ctx: AxisTestContext, axis1_ctx: AxisTestContext, logger):
        # 加载上下文
        load_ctx = axis0_ctx
        # 驱动上下文
        driver_ctx = axis1_ctx
        if driver_ctx.name == 'top-odrive.black':
            # odrive.utils.start_liveplotter(lambda: [driver_ctx.odrv_ctx.handle.vbus_voltage])
            odrive.utils.start_liveplotter(lambda: [driver_ctx.handle.motor.current_control.Iq_measured, 
                                                    driver_ctx.handle.motor.current_control.Iq_setpoint])

        # Set up viscous fluid load
        logger.debug("activating load on {}...".format(load_ctx.name))
        load_ctx.handle.controller.config.vel_integrator_gain = 0
        load_ctx.handle.motor.config.current_lim = self._load_current
        load_ctx.odrv_ctx.handle.config.brake_resistance = 0 # disable brake resistance, the power will go into the bus
        load_ctx.handle.controller.set_vel_setpoint(0, 0)

        request_state(load_ctx, AXIS_STATE_CLOSED_LOOP_CONTROL)

        # 驱动测试
        driver_test = TestHighVelocity(
                override_current_limit=self._driver_current,
                load_current=self._load_current, brake=False)
        driver_test.check_preconditions(driver_ctx, logger)
        driver_test.run_test(driver_ctx, logger)

        # put load to idle as quickly as possible, otherwise, because the brake resistor is disabled,
        # it will try to put the braking power into the power rail where it has nowhere to go.
        request_state(load_ctx, AXIS_STATE_IDLE)
        request_state(driver_ctx, AXIS_STATE_IDLE)

class TestSelfLoadedPosVelDistribution(DualAxisTest):
    """
    Uses an ODrive mechanically connected to itself to test a distribution of
    speeds and currents. Since it's connected to itself, we can be a lot less
    strict about the brake resistor power use.
    """
    # 初始化实例，rpm_range 表示每分钟转数范围，load_current_range 表示加载电流范围
    # driver_current_lim 表示驱动电流限值
    def __init__(self, rpm_range=1000, load_current_range=10, driver_current_lim=20):
        # 每分钟转数范围
        self._rpm_range = rpm_range
        # 加载电流范围
        self._load_current_range = load_current_range
        # 驱动电流限值
        self._driver_current_lim = driver_current_lim

    # 执行当前测试用例，axis0_ctx 表示轴0的测试上下文，axis1_ctx 表示轴1的测试上下文，logger 表示日志记录器
    def run_test(self, axis0_ctx: AxisTestContext, axis1_ctx: AxisTestContext, logger):
        # 加载上下文
        load_ctx = axis0_ctx
        # 驱动上下文
        driver_ctx = axis1_ctx

        logger.debug("Iload range: {} A, Idriver: {} A".format(self._load_current_range, self._driver_current_lim))

        # max speed for rig in counts/s for each encoder (may be different CPR)
        # 最大每分钟转数
        max_rpm = min(self._rpm_range, get_max_rpm(driver_ctx), get_max_rpm(load_ctx))
        # 驱动最大速度
        driver_max_speed = max_rpm / 60 * driver_ctx.yaml['encoder-cpr']
        # 加载最大速度
        load_max_speed = max_rpm / 60 * load_ctx.yaml['encoder-cpr']
        logger.debug("RPM range: {} = driver {} = load {}".format(max_rpm, driver_max_speed, load_max_speed))

        # Set up velocity controlled load
        logger.debug("activating load on {}".format(load_ctx.name))
        load_ctx.handle.controller.config.vel_integrator_gain = 0
        load_ctx.handle.controller.config.vel_limit = load_max_speed
        load_ctx.handle.motor.config.current_lim = 0 #load current to be set during runtime
        load_ctx.handle.controller.set_vel_setpoint(0, 0) # vel sign also set during runtime
        request_state(load_ctx, AXIS_STATE_CLOSED_LOOP_CONTROL)

        # Set up velocity controlled driver
        logger.debug("activating driver on {}".format(driver_ctx.name))
        driver_ctx.handle.motor.config.current_lim = self._driver_current_lim
        driver_ctx.handle.controller.config.vel_limit = driver_max_speed
        driver_ctx.handle.controller.set_vel_setpoint(0, 0)
        request_state(driver_ctx, AXIS_STATE_CLOSED_LOOP_CONTROL)

        # Spiral parameters
        # 命令速率
        command_rate = 500.0 #Hz (nominal, achived rate is less due to time.sleep approx)
        # 测试持续时间
        test_duration = 20.0 #s
        # 编号周期
        num_cycles = 3.0 # number of spiral "rotations"

        # 取自 time.monotonic()
        t_0 = time.monotonic()
        # t比例
        t_ratio = 0
        # 上次打印
        last_print = t_0
        while t_ratio < 1:
            t_ratio = (time.monotonic() - t_0) / test_duration
            # 相位
            phase = 2 * math.pi * num_cycles * t_ratio
            # 驱动速度
            driver_speed = t_ratio * driver_max_speed * math.sin(phase)
            # print(driver_speed)
            driver_ctx.handle.controller.set_vel_setpoint(driver_speed, 0)
            # 加载电流
            load_current = t_ratio * self._load_current_range * math.cos(phase)
            # 负载电流幅值
            Iload_mag = abs(load_current)
            # 负载电流符号
            Iload_sign = np.sign(load_current)
            # print("I: {}, vel {}".format(Iload_mag, Iload_sign * load_max_speed))
            load_ctx.handle.motor.config.current_lim = Iload_mag
            load_ctx.handle.controller.set_vel_setpoint(Iload_sign * load_max_speed, 0)

            test_assert_no_error(driver_ctx)
            test_assert_no_error(load_ctx)

            # log progress
            if time.monotonic() - last_print > 1:
                last_print = time.monotonic()
                logger.debug("Envelope  --  vel: {:.2f}, I: {:.2f}".format(t_ratio * driver_max_speed, t_ratio * self._load_current_range))

            time.sleep(1/command_rate)

        request_state(load_ctx, AXIS_STATE_IDLE)
        request_state(driver_ctx, AXIS_STATE_IDLE)
        test_assert_no_error(driver_ctx)
        test_assert_no_error(load_ctx)

class TestVelCtrlVsPosCtrl(DualAxisTest):
    """
    Uses one ODrive as a load operating in velocity control mode.
    The other ODrive tries to "fight" against the load in position mode.
    """
    # 执行当前测试用例，axis0_ctx 表示轴0的测试上下文，axis1_ctx 表示轴1的测试上下文，logger 表示日志记录器
    def run_test(self, axis0_ctx: AxisTestContext, axis1_ctx: AxisTestContext, logger):
        # 加载上下文
        load_ctx = axis0_ctx
        # 驱动上下文
        driver_ctx = axis1_ctx

        # Set up viscous fluid load
        logger.debug("activating load on {}...".format(load_ctx.name))
        load_ctx.handle.controller.config.vel_integrator_gain = 0
        load_ctx.handle.controller.vel_integrator_torque = 0
        set_limits(load_ctx, logger, vel_limit=100000, current_limit=50)
        load_ctx.handle.controller.set_vel_setpoint(0, 0)
        request_state(load_ctx, AXIS_STATE_CLOSED_LOOP_CONTROL)

        # Turn to some position
        logger.debug("using {} as driver against load, vel=100000...".format(driver_ctx.name))
        set_limits(driver_ctx, logger, vel_limit=100000, current_limit=50)
        # 初始位置
        init_pos = driver_ctx.handle.encoder.pos_estimate
        driver_ctx.handle.controller.set_pos_setpoint(init_pos + 100000, 0, 0)
        request_state(driver_ctx, AXIS_STATE_CLOSED_LOOP_CONTROL)
        for _ in range(int(4000/5)):
            logger.debug(str(driver_ctx.handle.motor.current_control.Iq_setpoint))
            time.sleep(0.005)

        test_assert_no_error(load_ctx)
        test_assert_no_error(driver_ctx)

        logger.debug("using {} as driver against load, vel=20000...".format(driver_ctx.name))
        set_limits(driver_ctx, logger, vel_limit=20000, current_limit=50)
        init_pos = driver_ctx.handle.encoder.pos_estimate
        driver_ctx.handle.controller.set_pos_setpoint(init_pos + 100000, 0, 0)
        request_state(driver_ctx, AXIS_STATE_CLOSED_LOOP_CONTROL)
        #for _ in range(int(5*4000/5)):
        #    logger.debug(str(driver_ctx.handle.motor.current_control.Iq_setpoint))
        #    time.sleep(0.005)
        time.sleep(7)

        odrive.utils.print_drv_regs("load motor ({})".format(load_ctx.name), load_ctx.handle.motor)
        odrive.utils.print_drv_regs("driver motor ({})".format(driver_ctx.name), driver_ctx.handle.motor)

        test_assert_no_error(load_ctx)
        test_assert_no_error(driver_ctx)

        ## Turn to another position
        #logger.debug("controlling against load, vel=40000...")
        #set_limits(axis1_ctx, logger, vel_limit=40000, current_limit=20)
        #init_pos = axis1_ctx.handle.encoder.pos_estimate
        #axis1_ctx.handle.controller.set_pos_setpoint(init_pos + 100000, 0, 0)
        #request_state(axis1_ctx, AXIS_STATE_CLOSED_LOOP_CONTROL)


# ASCII protocol helper functions
# gcode计算校验和，data 表示数据
def gcode_calc_checksum(data):
    from functools import reduce
    # a 表示已累计的异或校验值，b 表示下一个参与校验的字节
    return reduce(lambda a, b: a ^ b, data)
# gcode追加校验和，data 表示数据
def gcode_append_checksum(data):
    return data + b'*' + str(gcode_calc_checksum(data)).encode('ascii')
# 获取各行，port 表示端口
def get_lines(port):
    # 缓冲区
    buf = port.get_bytes(512, time.monotonic() + 0.2)
    # 行
    return [line.rstrip(b'\r') for line in buf.split(b'\n') if line.rstrip(b'\r')]

class TestAsciiProtocol(ODriveTest):
    # 执行当前测试用例，odrv_ctx 表示被测设备的访问上下文，logger 表示日志记录器
    def run_test(self, odrv_ctx: ODriveTestContext, logger):
        import odrive.serial_transport
        # 端口
        port = odrive.serial_transport.SerialStreamTransport(odrv_ctx.yaml['uart'], 115200)

        # send garbage to throw the device off track
        port.process_bytes(b"garbage\r\n\r\0trash\n")
        port.process_bytes(b"\n") # start a new clean line
        get_lines(port) # flush RX buffer

        # info command without checksum
        port.process_bytes(b"i\n")
        # check if it reports the serial number (among other things)
        # 各行
        lines = get_lines(port)
        # 预期行
        expected_line = ('Serial number: ' + odrv_ctx.yaml['serial-number']).encode('ascii')
        if not expected_line in lines:
            raise Exception("expected {} in ASCII protocol response but got {}".format(expected_line, str(lines)))

        # info command with checksum
        port.process_bytes(gcode_append_checksum(b"i") + b" ; a useless comment\n")
        # check if it reports the serial number with checksum (among other things)
        lines = get_lines(port)
        expected_line = gcode_append_checksum(('Serial number: ' + odrv_ctx.yaml['serial-number']).encode('ascii'))
        if not expected_line in lines:
            raise Exception("expected {} in ASCII protocol response but got {}".format(expected_line, str(lines)))

        port.process_bytes(b"p 0 2000 -10 0.002\n")
        time.sleep(0.01) # 1ms is too short, 2ms usually works, 10ms for good measure
        test_assert_eq(odrv_ctx.handle.axis0.controller.pos_setpoint, 2000, accuracy=0.001)
        test_assert_eq(odrv_ctx.handle.axis0.controller.vel_setpoint, -10, accuracy=0.001)
        test_assert_eq(odrv_ctx.handle.axis0.controller.current_setpoint, 0.002, accuracy=0.001)

        port.process_bytes(b"v 1 -21.1 0.32\n")
        time.sleep(0.01)
        test_assert_eq(odrv_ctx.handle.axis1.controller.vel_setpoint, -21.1, accuracy=0.001)
        test_assert_eq(odrv_ctx.handle.axis1.controller.current_setpoint, 0.32, accuracy=0.001)

        port.process_bytes(b"c 0 0.1\n")
        time.sleep(0.01)
        test_assert_eq(odrv_ctx.handle.axis0.controller.current_setpoint, 0.1, accuracy=0.001)

        # write arbitrary parameter
        port.process_bytes(b"w axis0.controller.pos_setpoint -123.456 ; comment\n")
        time.sleep(0.01)
        test_assert_eq(odrv_ctx.handle.axis0.controller.pos_setpoint, -123.456, accuracy=0.001)

        port.process_bytes(b"r axis0.controller.pos_setpoint\n")
        lines = get_lines(port)
        expected_line = b'-123.4560'
        if lines != [expected_line]:
            raise Exception("expected {} in ASCII protocol response but got {}".format(expected_line, str(lines)))

        # read/write enums
        port.process_bytes(b"r axis0.error\n")
        lines = get_lines(port)
        expected_line = b'0'
        if lines != [expected_line]:
            raise Exception("expected {} in ASCII protocol response but got {}".format(expected_line, str(lines)))

        test_assert_eq(odrv_ctx.axes[0].handle.current_state, AXIS_STATE_CLOSED_LOOP_CONTROL)
        port.process_bytes(b"w axis0.requested_state {}\n".format(AXIS_STATE_IDLE))
        time.sleep(0.01)
        test_assert_eq(odrv_ctx.axes[0].handle.current_state, AXIS_STATE_IDLE)

        # disable axes
        odrv_ctx.handle.axis0.controller.set_pos_setpoint(0, 0, 0)
        odrv_ctx.handle.axis1.controller.set_pos_setpoint(0, 0, 0)
        request_state(odrv_ctx.axes[0], AXIS_STATE_IDLE)
        request_state(odrv_ctx.axes[1], AXIS_STATE_IDLE)


class TestSensorlessControl(AxisTest):
    # 执行当前测试用例，axis_ctx 表示被测轴的访问上下文，logger 表示日志记录器
    def run_test(self, axis_ctx: AxisTestContext, logger):
        odrv0.axis0.controller.config.vel_gain = 5 / get_sensorless_vel(axis_ctx, 10000)
        odrv0.axis0.controller.config.vel_integrator_gain = 10 / get_sensorless_vel(axis_ctx, 10000)
        # 目标速度
        target_vel = get_sensorless_vel(axis_ctx, 20000)
        axis_ctx.handle.controller.set_vel_setpoint(target_vel, 0)
        request_state(axis_ctx, AXIS_STATE_SENSORLESS_CONTROL)
        # wait for spinup
        time.sleep(2)
        test_assert_eq(odrv0.axis0.encoder.vel_estimate, target_vel, range=2000)

        request_state(axis_ctx, AXIS_STATE_IDLE)
