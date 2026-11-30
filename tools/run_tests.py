#!/bin/env python3
#
# This script tests various functions of the ODrive firmware and
# the ODrive Python library.
#
# Usage:
# 1. adapt test-rig.yaml for your test rig.
# 2. ./run_tests.py

import yaml
import os
import sys
import threading
import traceback
import argparse
from odrive.tests import *
from odrive.utils import Logger, Event


# 对应全部并行，objects 表示对象列表，get_name 表示获取名称，callback 表示回调函数
def for_all_parallel(objects, get_name, callback):
    """
    Executes the specified callback for every object in the objects
    list concurrently. This function waits for all callbacks to
    finish and throws an exception if any of the callbacks throw
    an exception.
    """
    # 调用栈
    tracebacks = []

    # 运行回调函数，element 表示元素
    def run_callback(element):
        try:
            callback(element)
        except Exception as ex:
            tracebacks.append((get_name(element), ex))

    # Start a thread for each element in the list
    # 全部线程
    all_threads = []
    # 元素
    for element in objects:
        thread = threading.Thread(target=run_callback, args=(element,))
        thread.daemon = True
        thread.start()
        all_threads.append(thread)
    
    # Wait for all threads to complete
    # 线程
    for thread in all_threads:
        thread.join()

    if len(tracebacks) == 1:
        # 报文
        msg = "task {} failed.".format(tracebacks[0][0])
        raise Exception(msg) from tracebacks[0][1]
    elif len(tracebacks) > 1:
        msg = "task {} and {} failed.".format(
            tracebacks[0][0],
            "one other" if len(tracebacks) == 2 else str(len(tracebacks)-1) + " others"
            )
        raise Exception(msg) from tracebacks[0][1]


# 脚本路径
script_path=os.path.dirname(os.path.realpath(__file__))

# 解析器
parser = argparse.ArgumentParser(description='ODrive automated test tool\n')
parser.add_argument("--skip-boring-tests", action="store_true",
                    help="Skip the boring tests and go right to the high power tests")
parser.add_argument("--ignore", metavar='DEVICE', action='store', nargs='+',
                    help="Ignore one or more ODrives or axes")
parser.add_argument("--test-rig-yaml", type=argparse.FileType('r'),
                    help="test rig YAML file")
# parser.set_defaults(test_rig_yaml=script_path + '/test-rig-parallel.yaml')
parser.set_defaults(ignore=[])
# 参数
args = parser.parse_args()
# 测试测试台YAML
test_rig_yaml = yaml.load(args.test_rig_yaml)

# TODO: add --only option


# 全部测试
all_tests = []
if not args.skip_boring_tests:
    all_tests.append(TestFlashAndErase())
    all_tests.append(TestSetup())
    all_tests.append(TestMotorCalibration())
    #    # TODO: test encoder index search
    all_tests.append(TestEncoderOffsetCalibration())
    #    # TODO: hold down one motor while the other one does an index search (should fail)
    all_tests.append(TestClosedLoopControl())
    all_tests.append(TestStoreAndReboot())
    all_tests.append(TestEncoderOffsetCalibration()) # need to find offset _or_ index after reboot
    all_tests.append(TestClosedLoopControl())
else:
    all_tests.append(TestDiscoverAndGotoIdle())
    all_tests.append(TestEncoderOffsetCalibration(pass_if_ready=True))

all_tests.append(TestAsciiProtocol())
all_tests.append(TestSensorlessControl())

#all_tests.append(TestStepDirInput())
#all_tests.append(TestPWMInput())

if test_rig_yaml['type'] == 'parallel':
    #all_tests.append(TestHighVelocity())
    all_tests.append(TestHighVelocityInViscousFluid(load_current=35, driver_current=45))
    # all_tests.append(TestVelCtrlVsPosCtrl())
    # TODO: test step/dir
    # TODO: test sensorless
    # TODO: test ASCII protocol
    # TODO: test protocol over UART
elif test_rig_yaml['type'] == 'loopback':
    all_tests.append(TestSelfLoadedPosVelDistribution(
        rpm_range=3000, load_current_range=60, driver_current_lim=70))


print(str(args.ignore))
# 日志记录器
logger = Logger()

os.chdir(script_path + '/../Firmware')

# Build a dictionary of odrive test contexts by name
# ODrivesby名称
odrives_by_name = {}
# odrv_idx 为ODrive索引，odrv_yaml 为ODriveYAML参数
for odrv_idx, odrv_yaml in enumerate(test_rig_yaml['odrives']):
    # 名称
    name = odrv_yaml['name'] if 'name' in odrv_yaml else 'odrive{}'.format(odrv_idx)
    if not name in args.ignore:
        odrives_by_name[name] = ODriveTestContext(name, odrv_yaml)

# Build a dictionary of axis test contexts by name (e.g. odrive0.axis0)
# 各轴by名称
axes_by_name = {}
# 被测设备的访问上下文
for odrv_ctx in odrives_by_name.values():
    # axis_idx 表示轴索引，axis_ctx 表示被测轴的访问上下文
    for axis_idx, axis_ctx in enumerate(odrv_ctx.axes):
        if not axis_ctx.name in args.ignore:
            axes_by_name[axis_ctx.name] = axis_ctx

# Ensure mechanical couplings are valid
# 耦合关系
couplings = []
if test_rig_yaml['couplings'] is None:
    test_rig_yaml['couplings'] = {}
else:
    # 耦合
    for coupling in test_rig_yaml['couplings']:
        # c 表示一组机械耦合的轴，axis_name 表示轴名称
        c = [axes_by_name[axis_name] for axis_name in coupling if (axis_name in axes_by_name)]
        if len(c) > 1:
            couplings.append(c)

# 应用关闭令牌
app_shutdown_token = Event()

try:
    # 测试
    for test in all_tests:
        if isinstance(test, ODriveTest):
            # ODrive测试线程，odrv_name 为ODrive名称
            def odrv_test_thread(odrv_name):
                # 被测设备的访问上下文
                odrv_ctx = odrives_by_name[odrv_name]
                logger.notify('* running {} on {}...'.format(type(test).__name__, odrv_name))
                try:
                    test.check_preconditions(odrv_ctx,
                              logger.indent('  {}: '.format(odrv_name)))
                except:
                    raise PreconditionsNotMet()
                test.run_test(odrv_ctx,
                              logger.indent('  {}: '.format(odrv_name)))

            if test._exclusive:
                # ODrive设备对象
                for odrv in odrives_by_name:
                    odrv_test_thread(odrv)
            else:
                # 分配给本次并行测试的目标
                for_all_parallel(odrives_by_name, lambda x: type(test).__name__ + " on " + x, odrv_test_thread)

        elif isinstance(test, AxisTest):
            # 轴测试线程，axis_name 表示轴名称
            def axis_test_thread(axis_name):
                # Get all axes that are mechanically coupled with the axis specified by axis_name
                # conflicting_axes 表示冲突各轴，c 表示一组机械耦合的轴，a 表示当前耦合组合中的轴
                conflicting_axes = sum([c for c in couplings if (axis_name in [a.name for a in c])], [])
                # Remove duplicates
                conflicting_axes = list(set(conflicting_axes))
                # Acquire lock for all conflicting axes
                # 分配给本次并行测试的目标
                conflicting_axes.sort(key=lambda x: x.name) # prevent deadlocks
                # 被测轴的访问上下文
                axis_ctx = axes_by_name[axis_name]
                # 冲突轴
                for conflicting_axis in conflicting_axes:
                    conflicting_axis.lock.acquire()
                try:
                    if not app_shutdown_token.is_set():
                        # Run test on this axis
                        logger.notify('* running {} on {}...'.format(type(test).__name__, axis_name))
                        try:
                            test.check_preconditions(axis_ctx,
                                        logger.indent('  {}: '.format(axis_name)))
                        except:
                            raise PreconditionsNotMet()
                        test.run_test(axis_ctx,
                                    logger.indent('  {}: '.format(axis_name)))
                    else:
                        logger.warn('- skipping {} on {}'.format(type(test).__name__, axis_name))
                except:
                    app_shutdown_token.set()
                    raise
                finally:
                    # Release all conflicting axes
                    for conflicting_axis in conflicting_axes:
                        conflicting_axis.lock.release()

            # 分配给本次并行测试的目标
            for_all_parallel(axes_by_name, lambda x: type(test).__name__ + " on " + x, axis_test_thread)

        elif isinstance(test, DualAxisTest):
            # 双轴轴测试线程，coupling 表示耦合
            def dual_axis_test_thread(coupling):
                # coupling_name 表示耦合名称，a 表示当前耦合组合中的轴
                coupling_name = "...".join([a.name for a in coupling])
                # Remove duplicates
                # 耦合各轴
                coupled_axes = list(set(coupling))
                # Acquire lock for all conflicting axes
                # 分配给本次并行测试的目标
                coupled_axes.sort(key=lambda x: x.name) # prevent deadlocks
                # 被测轴的访问上下文
                for axis_ctx in coupled_axes:
                    axis_ctx.lock.acquire()
                try:
                    if not app_shutdown_token.is_set():
                        # Run test on this axis
                        logger.notify('* running {} on {}...'.format(type(test).__name__, coupling_name))
                        try:
                            test.check_preconditions(coupled_axes[0], coupled_axes[1],
                                        logger.indent('  {}: '.format(coupling_name)))
                        except:
                            raise PreconditionsNotMet()
                        test.run_test(coupled_axes[0], coupled_axes[1],
                                    logger.indent('  {}: '.format(coupling_name)))
                    else:
                        logger.warn('- skipping {} on {}...'.format(type(test).__name__, coupling_name))
                except:
                    app_shutdown_token.set()
                    raise
                finally:
                    # Release all conflicting axes
                    for axis_ctx in coupled_axes:
                        axis_ctx.lock.release()

            # x 表示分配给本次并行测试的目标，a 表示当前耦合组合中的轴
            for_all_parallel(couplings, lambda x: type(test).__name__ + " on " + "..".join([a.name for a in x]), dual_axis_test_thread)

        else:
            logger.warn("ignoring unknown test type {}".format(type(test)))

except:
    logger.error(traceback.format_exc())
    logger.debug('=> Test failed. Please wait while I secure the test rig...')
    try:
        # dont安全之后失败
        dont_secure_after_failure = False # TODO: disable
        if not dont_secure_after_failure:
            # ODrive复位线程，odrv_name 为ODrive名称
            def odrv_reset_thread(odrv_name):
                # 被测设备的访问上下文
                odrv_ctx = odrives_by_name[odrv_name]
                #run("make erase PROGRAMMER='" + odrv_ctx.yaml['programmer'] + "'", logger, timeout=30)
                odrv_ctx.handle.axis0.requested_state = AXIS_STATE_IDLE
                odrv_ctx.handle.axis1.requested_state = AXIS_STATE_IDLE
                dump_errors(odrv_ctx.axes[0], logger)
                dump_errors(odrv_ctx.axes[1], logger)

            # 分配给本次并行测试的目标
            for_all_parallel(odrives_by_name, lambda x: x['name'], odrv_reset_thread)
    except:
        logger.error('///////////////////////////////////////////')
        logger.error('/// CRITICAL: COULD NOT SECURE TEST RIG ///')
        logger.error('///     CUT THE POWER IMMEDIATELY!      ///')
        logger.error('///////////////////////////////////////////')
    else:
        logger.error('some test failed!')
else:
    logger.success('All tests succeeded!')
