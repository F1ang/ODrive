
import test_runner

import time
from math import pi
import os

import fibre
from fibre.utils import Logger
from test_runner import *

class TestStoreAndReboot():
    """
    Stores the current configuration to NVM and reboots.
    """

    # 枚举适用的测试组合，testrig 表示测试台
    def get_test_cases(self, testrig: TestRig):
        # 目标ODrive设备
        for odrive in testrig.get_components(ODriveComponent):
            yield (odrive, None)

    # 运行使用值列表，odrive 表示目标ODrive设备，values 表示值列表，logger 表示日志记录器
    def run_with_values(self, odrive: ODriveComponent, values: list, logger: Logger):
        logger.debug("storing configuration and rebooting...")

        # 值
        for value in values:
            odrive.handle.config.brake_resistance = value
        
        odrive.save_config_and_reboot()

        odrive.prepare(logger)

        logger.debug("verifying configuration after reboot...")
        test_assert_eq(odrive.handle.config.brake_resistance, values[-1], accuracy=0.01)

    # 执行当前测试用例，odrive 表示目标ODrive设备，logger 表示日志记录器
    def run_test(self, odrive: ODriveComponent, logger: Logger):
        self.run_with_values(odrive, [0.5, 1.0, 1.5], logger)
        self.run_with_values(odrive, [2.5, 3.7], logger)
        self.run_with_values(odrive, [0.47], logger)

# 测试
tests = [TestStoreAndReboot()]

if __name__ == '__main__':
    test_runner.run(tests)
