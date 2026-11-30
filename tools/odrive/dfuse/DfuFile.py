import argparse
import sys
import struct
import binascii

# 已命名，tuple 表示元组，names 表示名称列表
def named(tuple,names):
    return dict(zip(names,tuple))

# 解析，fmt 表示格式，data 表示数据，names 表示名称列表
def parse(fmt,data,names):
    return named(struct.unpack(fmt,data),names)

# 执行fileunpack，f 表示正在读取的固件文件流，fmt 表示格式，names 表示名称列表
def fileunpack(f, fmt, names):
    # 取自 struct.calcsize(fmt)
    n = struct.calcsize(fmt)
    return parse(fmt, f.read(n), names)

class DfuFile:
    # 初始化实例，path 表示对象或文件的访问路径
    def __init__(self, path):
        # 目标列表
        self.targets = list()
        # 设备信息
        self.devInfo = dict()

        try:
            # 取自 open(path, 'rb')
            dfufile = open(path, 'rb')
        except:
            raise argparse.ArgumentTypeError('Could not open file %r' % path)

        with dfufile:

            # 头部
            header = fileunpack(dfufile, "<5sBLB", ('signature', 'version', 'size', 'targets'))
            
            if header['signature'] != b'DfuSe':
                raise argparse.ArgumentTypeError('File signature does not match')
            if header['version'] != 1:
                raise argparse.ArgumentTypeError('Unsupport DfuSe file version')

            # 固件文件内的目标序号
            for t in range(header['targets']):
                # 目标前缀
                target_prefix = fileunpack(dfufile, "<6sBL255sLL", ('signature', 'alternate', 'named', 'name', 'size', 'elements'))
                if target_prefix['signature'] != b'Target':
                    raise argparse.ArgumentTypeError('Target signature does not match')
                
                # 目标
                target = {
                        'name': target_prefix['name'].decode('ascii').rstrip('\0'),
                        'alternate': target_prefix['alternate'],
                        'elements': list()
                        }

                # 当前目标中的数据元素编号
                for e in range(target_prefix['elements']):
                    # 元素前缀
                    element_prefix = fileunpack(dfufile,"<LL", ('address', 'size'))
                    # 元素
                    element = {
                            'address': element_prefix['address'],
                            'data': dfufile.read(element_prefix['size'])
                            }
                    target['elements'].append(element)
                
                self.targets.append(target)
            
            # 后缀
            suffix = fileunpack(dfufile, "<HHHH3sBL", ('fwVersion', 'pid', 'vid', 'dfuSpec', 'signature', 'length', 'crc'))
            if suffix['signature'] != b'UFD':
                raise argparse.ArgumentTypeError('File\'s suffix signature does not match')

            self.devInfo = dict(suffix)
            del(self.devInfo['signature'])
            del(self.devInfo['length'])
            del(self.devInfo['crc'])



