
import test_runner

from fibre.utils import Logger
from test_runner import *

class EncoderPassthrough():
    """
    Does nothing except passing encoder0 through.
    """

    # 枚举适用的测试组合，testrig 表示测试台
    def get_test_cases(self, testrig: TestRig):
        # 目标ODrive设备
        for odrive in testrig.get_components(ODriveComponent):
            # 编码器
            encoders = testrig.get_connected_components({
                'a': (odrive.encoders[0].a, False),
                'b': (odrive.encoders[0].b, False),
                'z': (odrive.encoders[0].z, False)
            }, EncoderComponent)

            # encoder 表示编码器，test_fixture 表示测试测试夹具
            yield AnyTestCase(*[(odrive.axes[0], test_fixture) for encoder, test_fixture in encoders])

    # 执行当前测试用例，axis_ctx 表示被测轴的访问上下文，logger 表示日志记录器
    def run_test(self, axis_ctx: ODriveAxisComponent, logger: Logger):
        logger.debug(f'Encoder {axis_ctx.num} was passed through')

# 测试
tests = [EncoderPassthrough()]

if __name__ == '__main__':
    test_runner.run(tests)
