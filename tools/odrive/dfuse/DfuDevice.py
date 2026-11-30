import usb.util
import time
import fractions
import array
import time
from odrive.dfuse.DfuState import DfuState
import math

# DFU请求发送
DFU_REQUEST_SEND = 0x21
# DFU请求接收
DFU_REQUEST_RECEIVE = 0xa1

# DFU分离
DFU_DETACH    = 0x00
# DFU下载
DFU_DNLOAD    = 0x01
# DFU上传
DFU_UPLOAD    = 0x02
# DFU获取状态
DFU_GETSTATUS = 0x03
# DFU清除状态
DFU_CLRSTATUS = 0x04
# DFU获取状态
DFU_GETSTATE  = 0x05
# DFU中止
DFU_ABORT     = 0x06

# 大小倍率
SIZE_MULTIPLIERS = {' ': 1, 'K': 1024, 'M' : 1024*1024}
# 最大传输大小
MAX_TRANSFER_SIZE = 2048

# Order is LSB first
# 地址到4字节，a 表示传入或枚举的DFU地址项
def address_to_4bytes(a):
    return [ a % 256, (a >> 8)%256, (a >> 16)%256, (a >> 24)%256 ]

# 创建异常，status 表示状态
def make_exception(status):
    if status[0] == 11: # errVENDOR
        # 后缀
        suffix = " - Try running \"odrivetool unlock\" and then try \"odrivetool dfu\" again."
    else:
        suffix = ""
    return RuntimeError("An error occured. Device Status: {!r}{}".format(status, suffix))

class DfuDevice:
    # 初始化实例，device 表示设备，timeout 表示超时
    def __init__(self, device, timeout = None):
        # 设备
        self.dev = device
        # 超时
        self.timeout = timeout
        # 配置
        self.cfg = self.dev[0]
        # 接口
        self.intf = None
        #self.dev.reset()
        self.cfg.set()
        # 扇区列表
        self.sectors = list(self.get_device_sectors())

    # 备用接口
    def alternates(self):
        # 接口
        return [(usb.util.get_string(self.dev, intf.iInterface), intf) for intf in self.cfg]

    # 设置复用，intf 表示接口
    def set_alternate(self, intf):
        if isinstance(intf, tuple):
            # 接口
            self.intf = intf[1]
        else:
            self.intf = intf
        
        self.intf.set_altsetting()

    # 控制报文，requestType 表示请求类型，request 表示请求，value 表示值，buffer 表示缓冲区
    # timeout 表示超时
    def control_msg(self, requestType, request, value, buffer, timeout=None):
        return self.dev.ctrl_transfer(requestType, request, value, self.intf.bInterfaceNumber, buffer, timeout=timeout)

    # 分离，timeout 表示超时
    def detach(self, timeout):
        return self.control_msg(DFU_REQUEST_SEND, DFU_DETACH, timeout, None)
    
    # 下载，blockNum 表示块编号，data 表示数据
    def dnload(self, blockNum, data):
        # 计数
        cnt = self.control_msg(DFU_REQUEST_SEND, DFU_DNLOAD, blockNum, list(data))
        return cnt
    
    # 上传，blockNum 表示块编号，size 表示大小
    def upload(self, blockNum, size):
        return self.control_msg(DFU_REQUEST_RECEIVE, DFU_UPLOAD, blockNum, size)

    # 获取状态，timeout 表示超时
    def get_status(self, timeout=None):
        # 状态
        status = self.control_msg(DFU_REQUEST_RECEIVE, DFU_GETSTATUS, 0, 6, timeout=timeout)
        return (status[0], status[4], status[1] + (status[2] << 8) + (status[3] << 16), status[5])
    
    # 清除状态
    def clear_status(self):
        self.control_msg(DFU_REQUEST_SEND, DFU_CLRSTATUS, 0, None)

    # 获取状态
    def get_state(self):
        # 报文
        msg = self.control_msg(DFU_REQUEST_RECEIVE, DFU_GETSTATE, 0, 1)

        # Second chance after giving the device some time to breathe.
        if len(msg) == 0:
            time.sleep(0.5)
            msg = self.control_msg(DFU_REQUEST_RECEIVE, DFU_GETSTATE, 0, 1)

        if len(msg) == 0:
            raise Exception("Could not get device state. Firmware upgrade will abort. "
                            "Please try again. If odrivetool can't find the device "
                            "anymore after this, follow the instructions in "
                            "https://docs.odriverobotics.com/odrivetool#device-firmware-update "
                            "(\"How to force DFU mode\").")
        return msg[0]

    # 中止
    def abort(self):
        self.control_msg(DFU_REQUEST_RECEIVE, DFU_ABORT, 0, 0)

    # 设置地址，ap 表示要设置的设备内存地址
    def set_address(self, ap):
        return self.dnload(0x0, [0x21] + address_to_4bytes(ap))

    # 解除保护
    def unprotect(self):
        # alt 表示备用，a 表示传入或枚举的DFU地址项
        alt = [a for a in self.alternates() if a[0].startswith("@Device Feature/")]
        assert(len(alt) == 1)
        self.set_alternate_safe(alt[0])

        self.dnload(0x0, [0x92])
        # 状态
        status = self.get_status()
        if status[1] != DfuState.DFU_DOWNLOAD_BUSY:
            raise make_exception(status)

    # 写入，block 表示块，data 表示数据
    def write(self, block, data):
        return self.dnload(block + 2, data)

    # 读取，block 表示块，size 表示大小
    def read(self, block, size):
        return self.upload(block + 2, size)
    
    # 擦除，pa 表示待擦除页的地址
    def erase(self, pa):
        return self.dnload(0x0, [0x41] + address_to_4bytes(pa))

    # 退出
    def leave(self):
        return self.dnload(0x0, []) # Just send an empty data.

    # 等待while状态，state 表示状态，timeout 表示超时
    def wait_while_state(self, state, timeout=None):
        if not isinstance(state, (list, tuple)):
            # 各状态
            states = (state,)
        else:
            states = state

        try:
            # 状态
            status = self.get_status()
        except:
            time.sleep(0.100)
            status = self.get_status()
        
        while (status[1] in states):
            # 已申请超时
            claimed_timeout = status[2]
            # 实际超时
            actual_timeout = int(max(timeout or 0, claimed_timeout))
            #print("timeout = %f, claimed = %f" % (timeout, status[2]))
            #time.sleep(timeout)
            status = self.get_status(timeout=actual_timeout)
        
        return status

    ## High level functions ##
    # by ODrive Robotics

    # 获取设备扇区列表
    def get_device_sectors(self):
        """
        Returns a list of all sectors on the device.
        Each sector is represented as a dictionary with the following keys:
        - name: name of the associated memory region (e.g. "Internal Flash")
        - alt: USB alternate setting associated with this memory region
        - addr: Start address of the sector (e.g. 0x08004000 for the second flash sectors)
        - baseaddr: Start address of the memory region associated with the sector
                    (e.g. 0x08000000 for all flash sectors)
        - len: Number of bytes in the sector
        """
        # name 表示名称，alt 表示备用
        for name, alt in self.alternates():
            # example for name:
            # '@Internal Flash  /0x08000000/04*016Kg,01*064Kg,07*128Kg'
            # label 表示标签，layout 表示布局
            label, baseaddr, layout = name.split('/')
            # 基地址
            baseaddr = int(baseaddr, 0) # convert hex to decimal
            # 地址
            addr = baseaddr

            # 扇区
            for sector in layout.split(','):
                # 重复
                repeat, size = map(int, sector[:-2].split('*'))
                # 大小
                size *= SIZE_MULTIPLIERS[sector[-2].upper()]
                # 模式
                mode = sector[-1]

                while repeat > 0:
                    # TODO: verify if the section is writable
                    yield {
                        'name': label.strip().strip('@'),
                        'alt': alt,
                        'baseaddr': baseaddr,
                        'addr': addr,
                        'len': size,
                        'mode': mode
                    }

                    addr += size
                    repeat -= 1

    # 设置复用安全，alt 表示备用
    def set_alternate_safe(self, alt):
        self.set_alternate(alt)
        if self.get_state() == DfuState.DFU_ERROR:
            self.clear_status()
            self.wait_while_state(DfuState.DFU_ERROR)

    #def clear_error(self)
    # 设置地址安全，addr 表示地址
    def set_address_safe(self, addr):
        self.set_address(addr)
        # 状态
        status = self.wait_while_state(DfuState.DFU_DOWNLOAD_BUSY)
        if status[1] != DfuState.DFU_DOWNLOAD_IDLE:
            raise make_exception(status)
        # take device out of DFU_DOWNLOAD_SYNC and into DFU_IDLE
        self.abort()
        status = self.wait_while_state(DfuState.DFU_DOWNLOAD_SYNC)
        if status[1] != DfuState.DFU_IDLE:
            raise make_exception(status)
        

    # 擦除扇区，sector 表示扇区
    def erase_sector(self, sector):
        self.set_alternate_safe(sector['alt'])
        self.erase(sector['addr'])
        # 状态
        status = self.wait_while_state(DfuState.DFU_DOWNLOAD_BUSY, timeout=sector['len']/32)
        if status[1] != DfuState.DFU_DOWNLOAD_IDLE:
            raise make_exception(status)

    # 写入扇区，sector 表示扇区，data 表示数据
    def write_sector(self, sector, data):
        self.set_alternate_safe(sector['alt'])
        self.set_address_safe(sector['addr'])

        # 传输大小
        transfer_size = math.gcd(sector['len'], MAX_TRANSFER_SIZE)
        
        # blocks 表示数据块，i 表示当前迭代的索引
        blocks = [data[i:i + transfer_size] for i in range(0, len(data), transfer_size)]
        # blocknum 表示当前数据块的编号，block 表示块
        for blocknum, block in enumerate(blocks):
            #print('write to {:08X} ({} bytes)'.format(
            #        sector['addr'] + blocknum * TRANSFER_SIZE, len(block)))
            self.write(blocknum, block)
            # 状态
            status = self.wait_while_state(DfuState.DFU_DOWNLOAD_BUSY)
            if status[1] != DfuState.DFU_DOWNLOAD_IDLE:
                raise make_exception(status)

    # 读取指定的闪存扇区，sector 表示扇区
    def read_sector(self, sector):
        """
        Reads data from the specified sector
        Returns: a byte array containing the data
        """
        self.set_alternate_safe(sector['alt'])
        self.set_address_safe(sector['addr'])

        # 传输大小
        transfer_size = math.gcd(sector['len'], MAX_TRANSFER_SIZE)
        #blocknum_offset = int((sector['addr'] - sector['baseaddr']) / transfer_size)

        
        # 数据
        data = array.array(u'B')
        # 当前数据块的编号
        for blocknum in range(int(sector['len'] / transfer_size)):
            #print('read at {:08X}'.format(sector['addr'] + blocknum * TRANSFER_SIZE))
            # 设备块
            deviceBlock = self.read(blocknum, transfer_size)
            data.extend(deviceBlock)
        self.abort() # take device into DFU_IDLE
        return data

    # 跳转到应用，address 表示地址
    def jump_to_application(self, address):
        self.set_address_safe(address)
        #self.set_address(address)
        #status = self.wait_while_state(DfuState.DFU_DOWNLOAD_BUSY)
        #if status[1] != DfuState.DFU_DOWNLOAD_IDLE:
        #    raise make_exception(status)

        self.leave()
        # 状态
        status = self.wait_while_state(DfuState.DFU_MANIFEST_SYNC)
        if status[1] != DfuState.DFU_MANIFEST:
            raise make_exception(status)
