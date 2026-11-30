
import test_runner

import time
import math
import os
import numpy as np

from odrive.enums import *
from test_runner import *


# Teensy代码模板
teensy_code_template = """
void setup() {
  analogWriteResolution(10);
  // base clock of the PWM timer is 150MHz (on Teensy 4.0)
  int freq = 150000000/1024; // ~146.5kHz PWM frequency
  analogWriteFrequency({analog_out}, freq);

  // for filtering, assuming we have a 150 Ohm resistor, we need a capacitor of
  // 1/(150000000/1024)*2*pi/150 = 2.85954744646751e-07 F, that's ~0.33uF

  //pinMode({lpf_enable}, OUTPUT);
}

int i = 0;
void loop() {
  i++;
  i = i & 0x3ff;
  if (digitalRead({analog_reset}))
    i = 0;
  analogWrite({analog_out}, i);
  delay(1);
}
"""


class TestAnalogInput():
    """
    Verifies the Analog input.

    The Teensy generates a PWM signal with a duty cycle that follows a sawtooth signal
    with a period of 1 second. The signal should be connected to the ODrive's
    analog input through a low-pass-filter.

                    ___                   ___
    Teensy PWM ----|___|-------o---------|___|----- ODrive Analog Input
                  150 Ohm      |        150 Ohm
                              === 
                               | 330nF
                               |
                              GND

    """

    # 枚举适用的测试组合，testrig 表示测试台
    def get_test_cases(self, testrig: TestRig):
        # 目标ODrive设备
        for odrive in testrig.get_components(ODriveComponent):
            # odrive_gpio_num 为ODriveGPIO编号，odrive_gpio 为ODriveGPIO参数
            for odrive_gpio_num, odrive_gpio in [(2, odrive.gpio3), (3, odrive.gpio4)]:
                # 备选项
                alternatives = []
                # 低通滤波器
                lpfs = [(gpio, TestFixture.all_of(tf1, tf2)) for lpf, tf1 in testrig.get_connected_components(odrive_gpio, LowPassFilterComponent)
                                                             for gpio, tf2 in testrig.get_connected_components(lpf.en, LinuxGpioComponent)]
                # lpf 表示低通滤波器，tf1 表示夹具1
                for lpf, tf1 in lpfs:
                    # teensy_gpio 为TeensyGPIO参数，tf2 表示夹具2
                    for teensy_gpio, tf2 in testrig.get_connected_components(odrive_gpio, TeensyGpio):
                        # 测试台上的Teensy辅助控制板
                        teensy = teensy_gpio.parent
                        # 本次操作使用的GPIO引脚
                        for gpio in teensy.gpios:
                            # local_gpio 表示本地GPIO，tf3 表示夹具3
                            for local_gpio, tf3 in testrig.get_connected_components(gpio, LinuxGpioComponent):
                                alternatives.append([odrive, lpf, odrive_gpio_num, teensy, teensy_gpio, gpio, local_gpio, TestFixture.all_of(tf1, tf2, tf3)])
                yield AnyTestCase(*alternatives)


    # 执行当前测试用例，odrive 表示目标ODrive设备，lpf_enable 表示低通滤波器启用
    # analog_in_num 表示模拟量in编号，teensy 表示测试台上的Teensy辅助控制板
    # teensy_analog_out 为Teensy模拟量输出，teensy_analog_reset 为Teensy模拟量复位
    # analog_reset_gpio 表示模拟量复位GPIO，logger 表示日志记录器
    def run_test(self, odrive: ODriveComponent, lpf_enable: LinuxGpioComponent, analog_in_num: int, teensy: TeensyComponent, teensy_analog_out: Component, teensy_analog_reset: Component, analog_reset_gpio: LinuxGpioComponent, logger: Logger):
        # 代码
        code = teensy_code_template.replace("{analog_out}", str(teensy_analog_out.num)).replace("{analog_reset}", str(teensy_analog_reset.num)) #.replace("lpf_enable", str(lpf_enable.num))
        teensy.compile_and_program(code)
        analog_reset_gpio.config(output=True)
        analog_reset_gpio.write(True)
        lpf_enable.config(output=True)
        lpf_enable.write(False)

        logger.debug("Set up analog input...")
        
        # 最小数值
        min_val = -20000
        # 最大数值
        max_val = 20000
        # 周期
        period = 1.025 # period in teensy code is 1s, but due to tiny overhead it's a bit longer

        # 模拟量映射
        analog_mapping = [
            None, #odrive.handle.config.gpio1_analog_mapping,
            None, #odrive.handle.config.gpio2_analog_mapping,
            odrive.handle.config.gpio3_analog_mapping,
            odrive.handle.config.gpio4_analog_mapping,
            None, #odrive.handle.config.gpio5_analog_mapping,
        ][analog_in_num]

        odrive.disable_mappings()
        setattr(odrive.handle.config, 'gpio' + str(analog_in_num+1) + '_mode', GPIO_MODE_ANALOG_IN)
        analog_mapping.endpoint = odrive.handle.axis0.controller._input_pos_property
        analog_mapping.min = min_val
        analog_mapping.max = max_val
        odrive.save_config_and_reboot()

        analog_reset_gpio.write(False)
        # 数据
        data = record_log(lambda: [odrive.handle.axis0.controller.input_pos], duration=5.0)

        # Expect mean error to be at most 2% (of the full scale).
        # Expect there to be less than 2% outliers, where an outlier is anything that is more than 5% (of full scale) away from the expected value.
        # 全部范围
        full_range = abs(max_val - min_val)
        # slope 表示斜率，offset 表示偏移，fitted_curve 表示拟合曲线
        slope, offset, fitted_curve = fit_sawtooth(data, min_val, max_val, sigma=30)
        test_assert_eq(slope, (max_val - min_val) / period, accuracy=0.005) 
        test_curve_fit(data, fitted_curve, max_mean_err = full_range * 0.03, inlier_range = full_range * 0.05, max_outliers = len(data[:,0]) * 0.02)

# 测试
tests = [TestAnalogInput()]

if __name__ == '__main__':
    test_runner.run(tests)
