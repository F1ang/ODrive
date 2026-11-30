#!/usr/bin/python2

# run openocd (0.9.0) with :
# $ openocd -f interface/stlink-v2.cfg -f target/stm32f4x.cfg &> /dev/null &
# then run
# $ python sampler.py path_to_myelf_with_symbols
# ctrl-c to stop sampling.
# To terminate the openocd session, enter command "fg" then do ctrl-c.

import sys
import time
import telnetlib
import subprocess
from bisect import bisect_right
import operator

class OpenOCDCMSampler(object):

    # 初始化实例，host 表示主机，port 表示端口
    def __init__(self, host='localhost', port=4444):

        # 网络
        self.net = telnetlib.Telnet(host, port)
        self.net.read_very_eager()

        # 表
        self.table = []
        # 索引列表
        self.indexes = set()

    # 释放实例持有的资源
    def __del__(self):
        self.net.write(b'exit\r\n')
        self.net.read_until(b'exit\r\n', 1)
        self.net.close()

    # 读取程序计数器
    def getpc(self):

        self.net.write(b'mrw 0xE000101C\r\n')
        # 结果
        res = self.net.read_until(b'\r\n\r> ', 1)

        if res:
            # 前缀
            prefix = res[0:16]
            # 编号
            num    = res[16:-5]
            res    = res[-15:0]

            if prefix == b'mrw 0xE000101C\r\n':
                return int(num)

        return 0


    # 初始化符号表，elf 表示待解析符号的ELF文件，symbol_dump_cmd 表示符号导出命令
    def initSymbols(self, elf, symbol_dump_cmd='arm-none-eabi-nm'):
        # 进程
        proc = subprocess.Popen([symbol_dump_cmd, '-CS', '--size-sort', elf], stdout=subprocess.PIPE)
        # 行
        for line in proc.stdout.readlines():
            # 字段
            field = line.split()

            try:
                # For using nm -CS
                if field[2] in (b't', b'T', b'w', b'W'):
                    # 地址
                    addr = int(field[0], 16)
                    # 待调用的函数
                    func = b' '.join(field[3:])
                    # 大小
                    size = int(field[1], 16)
                # # For using readelf -s
                # if field[3] == b'FUNC':
                #     addr = int(field[1], 16) - 1 # For some reason readelf dumps the func addr off by 1
                #     func = field[7]
                #     size = int(field[2])
                    if addr not in self.indexes:
                        self.table.append((addr, func, size))
                        self.indexes.add(addr)
            except IndexError:
                pass

        self.table.sort()
        # addrs 表示地址列表，x 表示符号记录中的地址，y 表示符号记录的第二个字段，z 表示符号记录的第三个字段
        self.addrs = [ x for (x, y, z) in self.table ]


    # 待调用的函数，pc 表示程序计数器
    def func(self, pc):

        if pc == 0 or pc == 0xFFFFFFFF:
            return ('', 0)

        # 取自 bisect_right(self.addrs, pc)
        i = bisect_right(self.addrs, pc)
        if i:
            # addr 表示地址，symb 表示符号，size 表示大小
            addr, symb, size = self.table[i-1]
            if pc >= addr and pc <= addr + size:
                return (symb, addr)

        return ('', 0)


if __name__ == '__main__':

    # 采样器
    sampler = OpenOCDCMSampler('localhost', 4444)
    sampler.initSymbols(sys.argv[1])

    # 总量
    total = 0
    # 计数表
    countmap = { }
    # 地址映射
    pcmap = { }
    # 函数映射
    funcmap = { }
    # 启动
    start = time.time()

    try:
        while True:
            # 程序计数器
            pc = sampler.getpc()

            if pc in pcmap:
                pcmap[pc] += 1
            else:
                pcmap[pc] = 1

            # func 表示待调用的函数，addr 表示地址
            func, addr = sampler.func(pc)

            if(func == 'ADC_IRQ_Dispatch'):
                funcmap[pc] = 1

            if not addr:
                continue

            if func in countmap:
                countmap[func] += 1
                total += 1
            else:
                countmap[func] = 1
                total += 1

            # 当前
            cur = time.time()
            if cur - start > 5.0:

                # tmp = sorted(funcmap)
                # for k in tmp:
                #     print(hex(k))

                # 临时值
                tmp = sorted(countmap.items(), key=operator.itemgetter(1)) #, reverse=True)
                # k 表示当前迭代的索引，v 表示与当前键相对应的统计项
                for k, v in tmp:
                    print('{:05.2f}% {}'.format((v * 100.) / total, k.decode('UTF-8')))
                    # print('{:06.2f} clocks : {}'.format((v * 10500) / total, k))
                start = cur
                print('{} Samples'.format(total))
                print('')
                # total = 0
                # countmap = { }
                # pcmap = { }

    except KeyboardInterrupt:
        pcmap = sorted(pcmap.items(), key=operator.itemgetter(1), reverse=True)
        # 计数
        pcmap = [(hex(addr), count) for addr, count in pcmap]
