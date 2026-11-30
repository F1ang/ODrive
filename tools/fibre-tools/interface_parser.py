
from abc import ABC, abstractmethod
from collections import OrderedDict
import json
import jsonschema
import os
import re
from typing import List, NamedTuple
import yaml

from type_info import TypeInfo, BitfieldInfo, FlagInfo, EnumInfo, EnumeratorInfo, ClassInfo, FunctionInfo, ArgInfo, AttributeInfo, ResolvedTypeRef
from type_registry import TypeRegistry, TypeNameRef

class SourceInfo(NamedTuple):
    # 文件
    file: str
    # 行
    line: int

# Source: https://stackoverflow.com/a/53647080/3621512
class SafeLineLoader(yaml.SafeLoader):
    # 初始化实例，document_name 表示文档名称，stream 表示数据流
    def __init__(self, document_name, stream):
        super(SafeLineLoader, self).__init__(stream)
        # 文档名称
        self.document_name = document_name
        # 行号
        self.linenos = {}

    # 组合节点，parent 表示父对象，index 表示索引
    def compose_node(self, parent, index):
        # the line number where the previous token has ended (plus empty lines)
        # 行
        line = self.line
        # 节点
        node = super(SafeLineLoader, self).compose_node(parent, index)
        node.__line__ = line + 1
        if parent is None:
            node.path = []
        return node

    # 构造映射，node 表示节点，deep 表示是否递归处理嵌套内容
    def construct_mapping(self, node, deep=False):
        self.flatten_mapping(node)
        # key_node 表示键节点，value_node 表示值节点
        for key_node, value_node in node.value:
            value_node.path = node.path + [key_node.value]
        # 对数
        pairs = self.construct_pairs(node)
        # k 表示当前迭代的索引，v 表示当前条目的定义或数值
        if len(set([k for k, v in pairs])) != len(pairs):
                raise Exception("duplicate keys")
        #import ipdb; ipdb.set_trace()
        self.linenos['.'.join(node.path)] = SourceInfo(self.document_name, node.__line__)
        return OrderedDict(pairs)


# 构造键值映射，elem 表示元素，key 表示键
def get_dict(elem, key):
    return elem.get(key, None) or OrderedDict()

# 字典
dictionary = [] # TODO

# 获取单词，string 表示字符串
def get_words(string):
    """
    Splits a string in PascalCase or MACRO_CASE into a list of lower case words
    """
    if string.isupper():
        # 标识符拆分出的一个单词
        return [w.lower() for w in string.split('_')]
    else:
        # 正则表达式
        regex = ''.join((re.escape(w) + '|') for w in dictionary) + '[a-z0-9]+|[A-Z][a-z0-9]*'
        return [(w if w in dictionary else w.lower()) for w in re.findall(regex, string)]

# 到pascal用例，s 表示待转换命名格式的字符串，w 表示标识符拆分出的一个单词
def to_pascal_case(s): return ''.join([(w.title() if not w in dictionary else w) for w in get_words(s)])


class Loader():
    # 初始化实例，registry 表示注册表
    def __init__(self, registry):
        # 脚本路径
        script_path = os.path.dirname(os.path.realpath(__file__))
        # 打开的文件对象
        with open(os.path.join(script_path, 'interface-schema.json')) as fp:
            # 模式
            schema = json.load(fp)
        # 校验器
        self._validator = jsonschema.Draft4Validator(schema)
        # 注册表
        self._registry = registry

        # 命名空间
        ns = registry.global_namespace.ns_from_path(('io', 'fibreframework'), construct_if_missing=True)
        ns.add_type(OpaqueTypeInfo('int8'), py_ref_type=('Int8Property',), py_val_type=('int',))
        ns.add_type(OpaqueTypeInfo('uint8'), py_ref_type=('Uint8Property',), py_val_type=('int',))
        ns.add_type(OpaqueTypeInfo('int16'), py_ref_type=('Int16Property',), py_val_type=('int',))
        ns.add_type(OpaqueTypeInfo('uint16'), py_ref_type=('Uint16Property',), py_val_type=('int',))
        ns.add_type(OpaqueTypeInfo('int32'), py_ref_type=('Int32Property',), py_val_type=('int',))
        ns.add_type(OpaqueTypeInfo('uint32'), py_ref_type=('Uint32Property',), py_val_type=('int',))
        ns.add_type(OpaqueTypeInfo('int64'), py_ref_type=('Int64Property',), py_val_type=('int',))
        ns.add_type(OpaqueTypeInfo('uint64'), py_ref_type=('Uint64Property',), py_val_type=('int',))
        ns.add_type(OpaqueTypeInfo('float32'), py_ref_type=('Float32Property',), py_val_type=('float',))
        ns.add_type(OpaqueTypeInfo('bool'), py_ref_type=('BoolProperty',), py_val_type=('bool',))
        ns.add_type(OpaqueTypeInfo('endpoint_ref'), py_ref_type=('EndpointRefProperty',), py_val_type=('RemoteObject',))

    # 加载枚举从fata，enum 表示枚举，enum_data 表示枚举数据
    def load_enum_from_fata(self, enum, enum_data):
        pass # TODO

    # 获取属性接口，codec 表示编解码器
    def get_property_interface(self, codec):
        return None # TODO

    # 加载参数从数据，ns_path 表示命名空间路径，arg_data 表示参数数据，using 表示查找未限定类型名时使用的命名空间
    def load_args_from_data(self, ns_path, arg_data, using):
        # k 表示当前字典项的键，arg_data 表示参数数据
        for k, arg_data in arg_data.items():
            if isinstance(arg_data, str) or (not 'type' in arg_data):
                arg_data = {'type': arg_data}

            if isinstance(arg_data['type'], str):
                # 类型参考
                type_ref = TypeNameRef(self._registry, [ns_path, *using], arg_data['type'])
            else:
                # 类型
                type = self.load_type_from_data(ns_path, to_pascal_case(k), arg_data['type'], using)
                type_ref = ResolvedTypeRef(type)

            yield ArgInfo(k, type_ref, arg_data.get('doc', None))

    # 加载类型从数据，ns_path 表示命名空间路径，type_name 表示类型名称，type_data 表示类型数据
    # using 表示查找未限定类型名时使用的命名空间
    def load_type_from_data(self, ns_path, type_name, type_data, using: List[List['NamespaceInfo']]):
        # 命名空间
        ns = self._registry.global_namespace.ns_from_path(ns_path, construct_if_missing=True)

        if ('flags' in type_data):
            # 以位表示各个标志的字段
            bitfield = ns.get_type(type_name, kind=BitfieldInfo, construct_if_missing=True)

            # k 表示当前字典项的键，flag_data 表示标志数据
            for k, flag_data in type_data['flags'].items():
                if flag_data is None:
                    flag_data = {}
                bitfield.flags.append(FlagInfo(k,
                    flag_data.get('bit', bitfield.get_next_bit()),
                    flag_data.get('brief', None),
                    flag_data.get('doc', None)
                ))
                
            if 'nullflag' in type_data:
                bitfield.nullflag = type_data['nullflag']

            return bitfield

        elif ('values' in type_data):
            # 枚举
            enum = ns.get_type(type_name, kind=EnumInfo, construct_if_missing=True)

            for k, flag_data in type_data['values'].items():
                if flag_data is None:
                    flag_data = {}
                enum.enumerators.append(EnumeratorInfo(k,
                    flag_data.get('value', enum.get_next_value()),
                    flag_data.get('brief', None),
                    flag_data.get('doc', None)
                ))

            return enum

        else:
            # class type

            cls = ns.get_type(type_name, kind=ClassInfo, construct_if_missing=True)

            # 属性数据
            for k, attr_data in get_dict(type_data, 'attributes').items():
                if isinstance(attr_data, str):
                    attr_data = {'type': attr_data}
                elif not 'type' in attr_data:
                    attr_data['type'] = {}
                    if 'attributes' in attr_data: attr_data['type']['attributes'] = attr_data.pop('attributes')
                    if 'functions' in attr_data: attr_data['type']['functions'] = attr_data.pop('functions')
                    if 'implements' in attr_data: attr_data['type']['implements'] = attr_data.pop('implements')
                    if 'c_is_class' in attr_data: attr_data['type']['c_is_class'] = attr_data.pop('c_is_class')
                    if 'values' in attr_data: attr_data['type']['values'] = attr_data.pop('values')
                    if 'flags' in attr_data: attr_data['type']['flags'] = attr_data.pop('flags')
                    if 'nullflag' in attr_data: attr_data['type']['nullflag'] = attr_data.pop('nullflag')

                if isinstance(attr_data['type'], str):
                    if attr_data['type'].startswith('readonly '):
                        attr_data['type'] = attr_data['type'][len('readonly '):]
                        attr_data['readonly'] = True
                    # 类型参考
                    type_ref = TypeNameRef(self._registry, [(*ns_path, cls.name), *using], attr_data['type'])
                else:
                    # 类型
                    type = self.load_type_from_data((*ns_path, cls.name), to_pascal_case(k), attr_data['type'], using)
                    type_ref = ResolvedTypeRef(type)

                cls.attributes.append(AttributeInfo(k,
                    type_ref,
                    attr_data.get('readonly', False),
                    attr_data.get('brief', None),
                    attr_data.get('doc', None)
                ))

            # 函数数据
            for k, func_data in get_dict(type_data, 'functions').items():
                if func_data is None:
                    func_data = {}
                # 函数的输入参数列表
                in_args = list(self.load_args_from_data((*ns_path, cls.name), get_dict(func_data or {}, 'in'), using))
                # 输出参数
                out_args = list(self.load_args_from_data((*ns_path, cls.name), get_dict(func_data or {}, 'out'), using))
                cls.functions.append(FunctionInfo(k, in_args, out_args, func_data.get('brief', None), func_data.get('doc', None)))

            return cls


    # 加载从数据，data 表示数据
    def load_from_data(self, data):
        # using 表示查找未限定类型名时使用的命名空间，u 表示配置中导入的命名空间路径
        using = [tuple(u.split('.')) for u in (data.get('using', None) or [])]
        # 命名空间
        ns = tuple(data['ns'].split('.'))

        # 全部类型
        all_types = [
            *get_dict(data, 'interfaces').items(), # TODO: deprecate
            *get_dict(data, 'valuetypes').items(), # TODO: deprecate
            *get_dict(data, 'types').items(),
        ]

        # k 表示当前迭代的索引，type_data 表示类型数据
        for k, type_data in all_types:
            if k.startswith(':'):
                # 电流命名空间
                current_ns = ()
                k = k[1:]
            else:
                current_ns = ns
            # 长类型名称
            long_type_name = k.split('.')
            self.load_type_from_data(current_ns + tuple(long_type_name[:-1]), long_type_name[-1], type_data, using)

    # 加载从YAML文件，file 表示文件
    def load_from_yaml_file(self, file: str):
        # 打开的文件对象
        with open(file) as fp:
            # 加载器
            loader = SafeLineLoader(file, fp)
            # 文件内容
            file_content = loader.get_single_data()

        # 误差
        for err in self._validator.iter_errors(file_content):
            # TODO: print line number
            raise Exception(err.message + '\nat ' + str(list(err.absolute_path)))   

        file_content['using'] = ['io.fibreframework'] # TODO: remove
        self.load_from_data(file_content)


class OpaqueTypeInfo(TypeInfo):
    # 初始化实例，name 表示名称
    def __init__(self, name):
        # 名称
        self.name = name


if __name__ == "__main__":
    # 注册表
    registry = TypeRegistry()


    # 加载器
    loader = Loader(registry)
    loader.load_from_yaml_file('../../Firmware/odrive-interface.yaml')

    registry.resolve_all()
    
    # 接口1
    intf1 = registry.get_class('com.odriverobotics.ODrive')
    # 接口2
    intf2 = registry.get_class('com.odriverobotics.ODrive.Axis')
    # 接口3
    intf3 = registry.get_class('com.odriverobotics.ODrive.Axis.Config')
    # 接口4
    intf4 = registry.get_class('com.odriverobotics.ODrive.Motor')

    print(registry.get_py_ref_type_name(('com', 'odriverobotics', 'ODrive'), intf3))
    print(registry.get_py_ref_type_name(('com', 'odriverobotics', 'ODrive'), intf4))

    import ipdb; ipdb.set_trace()

