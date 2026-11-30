
import test_runner

import time
from math import pi, inf
import os

from fibre.utils import Logger
from test_runner import *
from odrive.enums import *

class FightingTest():
    # 枚举适用的测试组合，testrig 表示测试台
    def get_test_cases(self, testrig: TestRig):
        # Iterate through all pairs of axis+motor+encoder combos on the test rig
        # and return the ones that are connected through the motor shafts.
        # 全部组合
        all_combos = testrig.get_closed_loop_combos()
        # axis0 表示轴0，motor0 表示电机0，encoder0 表示编码器0，test_fixture0 表示测试测试夹具0
        # axis1 表示轴1，motor1 表示电机1，encoder1 表示编码器1，test_fixture1 表示测试测试夹具1
        for (axis0, motor0, encoder0, test_fixture0), (axis1, motor1, encoder1, test_fixture1) in itertools.combinations(all_combos, 2):
            # is_connected 表示是否已连接，test_fixture2 表示测试测试夹具2
            is_connected, test_fixture2 = testrig.check_connection(motor0.shaft, motor1.shaft)
            if not is_connected:
                continue # These two motors are not on the same physical axis
            # 测试测试夹具
            test_fixture = TestFixture.all_of(test_fixture0, test_fixture1, test_fixture2)
            yield axis0, motor0, encoder0, axis1, motor1, encoder1, test_fixture

    # 执行当前测试用例，axis0_ctx 表示轴0的测试上下文，motor0_ctx 表示电机0上下文，enc0_ctx 表示编码器0上下文
    def run_test(self, axis0_ctx: ODriveAxisComponent, motor0_ctx: MotorComponent, enc0_ctx: EncoderComponent,
                       # axis1_ctx 表示轴1的测试上下文，motor1_ctx 表示电机1上下文，enc1_ctx 表示编码器1上下文
                       # logger 表示日志记录器
                       axis1_ctx: ODriveAxisComponent, motor1_ctx: MotorComponent, enc1_ctx: EncoderComponent, logger: Logger):

        with SafeTerminator(logger, axis0_ctx, axis1_ctx):
            # 标称转每秒
            nominal_rps = 3.0
            # 标称速度
            nominal_vel = nominal_rps
            logger.debug(f'Testing closed loop velocity control at {nominal_rps} rounds/s...')

            axis0_ctx.handle.controller.config.control_mode = CONTROL_MODE_VELOCITY_CONTROL
            axis0_ctx.handle.controller.config.input_mode = INPUT_MODE_PASSTHROUGH
            axis0_ctx.handle.controller.input_vel = 0

            request_state(axis0_ctx, AXIS_STATE_CLOSED_LOOP_CONTROL)
            axis0_ctx.handle.controller.config.vel_limit = nominal_vel
            axis0_ctx.handle.controller.config.vel_limit_tolerance = 2
            axis0_ctx.handle.controller.input_vel = nominal_vel

            # 数据
            data = record_log(lambda: [axis0_ctx.handle.encoder.vel_estimate, axis1_ctx.handle.encoder.vel_estimate, axis0_ctx.handle.encoder.pos_estimate], duration=5.0)

            test_assert_no_error(axis0_ctx)
            test_assert_eq(axis0_ctx.handle.current_state, AXIS_STATE_CLOSED_LOOP_CONTROL)
            request_state(axis0_ctx, AXIS_STATE_IDLE)

            # axis0: encoder.vel_estimate
            # slope 表示斜率，offset 表示偏移，fitted_curve 表示拟合曲线
            slope, offset, fitted_curve = fit_line(data[:,(0,1)])
            test_assert_eq(slope, 0.0, range = nominal_vel * 0.02)
            test_assert_eq(offset, nominal_vel, accuracy = 0.05)
            test_curve_fit(data[:,(0,1)], fitted_curve, max_mean_err = nominal_vel * 0.3, inlier_range = nominal_vel * 0.5, max_outliers = len(data[:,0]) * 0.1)

            # axis1: encoder.vel_estimate
            slope, offset, fitted_curve = fit_line(data[:,(0,2)])
            test_assert_eq(slope, 0.0, range = nominal_vel * 0.02)
            test_assert_eq(offset, -nominal_vel, accuracy = 0.05)
            test_curve_fit(data[:,(0,2)], fitted_curve, max_mean_err = nominal_vel * 0.3, inlier_range = nominal_vel * 0.5, max_outliers = len(data[:,0]) * 0.1)

            # axis0: encoder.pos_estimate
            slope, offset, fitted_curve = fit_line(data[:,(0,3)])
            test_assert_eq(slope, nominal_vel, accuracy = 0.01)
            test_curve_fit(data[:,(0,3)], fitted_curve, max_mean_err = nominal_vel * 0.01, inlier_range = nominal_vel * 0.1, max_outliers = len(data[:,0]) * 0.01)

# 测试
tests = [
    FightingTest()
]

if __name__ == '__main__':
    test_runner.run(tests)
