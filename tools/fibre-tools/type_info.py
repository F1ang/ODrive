from abc import ABC, abstractmethod
from typing import List

class TypeInfo(ABC):
    pass

class TypeRef(ABC):
    @abstractmethod
    # 解析请求或完成异步操作
    def resolve(self) -> 'TypeInfo':
        pass

class ResolvedTypeRef(TypeRef):
    # 初始化实例，type 表示类型
    def __init__(self, type: 'TypeInfo'):
        assert isinstance(type, TypeInfo)
        # 类型
        self.type = type
    # 解析请求或完成异步操作
    def resolve(self):
        return self.type

class ArgInfo():
    # 初始化实例，name 表示名称，type 表示类型，doc 表示文档
    def __init__(self, name: str, type: TypeRef, doc: str):
        # 名称
        self.name = name
        # 类型
        self.type = type
        # 文档
        self.doc = doc

class FunctionInfo():
    # 初始化实例，name 表示名称，input_args 表示输入参数，output_args 表示输出参数，brief 表示简介
    # doc 表示文档
    def __init__(self, name: str, input_args: List[ArgInfo], output_args: List[ArgInfo], brief: str, doc: str):
        # 名称
        self.name = name
        # 输入参数
        self.input_args = input_args
        # 输出参数
        self.output_args = output_args
        # 简介
        self.brief = brief
        # 文档
        self.doc = doc

class AttributeInfo():
    # 初始化实例，name 表示名称，type 表示类型，readonly 表示只读，brief 表示简介，doc 表示文档
    def __init__(self, name: str, type: TypeRef, readonly: bool, brief: str, doc: str):
        # 名称
        self.name = name
        # 类型
        self.type = type
        # 只读
        self.readonly = readonly
        # 简介
        self.brief = brief
        # 文档
        self.doc = doc

class FlagInfo():
    # 初始化实例，name 表示名称，bit 表示位，brief 表示简介，doc 表示文档
    def __init__(self, name, bit, brief, doc):
        # 名称
        self.name = name
        # 简介
        self.brief = brief
        # 文档
        self.doc = doc
        # 位
        self.bit = bit

class EnumeratorInfo():
    # 初始化实例，name 表示名称，value 表示值，brief 表示简介，doc 表示文档
    def __init__(self, name, value, brief, doc):
        # 名称
        self.name = name
        # 简介
        self.brief = brief
        # 文档
        self.doc = doc
        # 值
        self.value = value

class ClassInfo(TypeInfo):
    # 标签
    label = 'class'

    @staticmethod
    # 创建空，name 表示名称
    def make_empty(name: str):
        return ClassInfo(name, [], [])

    # 初始化实例，name 表示名称，functions 表示函数列表，attributes 表示属性列表
    def __init__(self, name: str, functions: List[FunctionInfo], attributes: List[AttributeInfo]):
        # 名称
        self.name = name
        # 函数列表
        self.functions = functions
        # 属性列表
        self.attributes = attributes
        # Python参考类型
        self.py_ref_type = name # TODO

class BitfieldInfo(TypeInfo):
    # 标签
    label = 'bitfield'

    @staticmethod
    # 创建空，name 表示名称
    def make_empty(name: str):
        return BitfieldInfo(name, [])

    # 初始化实例，name 表示名称，flags 表示标志
    def __init__(self, name: str, flags: List[FlagInfo]):
        # 名称
        self.name = name
        # Python参考类型
        self.py_ref_type = 'Property[' + name + ']' # TODO
        # 标志
        self.flags = flags

    # 获取下一项位
    def get_next_bit(self):
        return 0 if len(self.flags) == 0 else (self.flags[-1].bit + 1)

class EnumInfo(TypeInfo):
    # 标签
    label = 'enum'

    @staticmethod
    # 创建空，name 表示名称
    def make_empty(name: str):
        return EnumInfo(name, [])

    # 初始化实例，name 表示名称，enumerators 表示枚举成员
    def __init__(self, name: str, enumerators: List[EnumeratorInfo]):
        # 名称
        self.name = name
        # Python参考类型
        self.py_ref_type = 'Property[' + name + ']' # TODO
        # 枚举成员
        self.enumerators = enumerators

    # 获取下一项值
    def get_next_value(self):
        return 0 if len(self.enumerators) == 0 else (self.enumerators[-1].value + 1)
