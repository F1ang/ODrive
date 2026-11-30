
from typing import List, Tuple

from type_info import TypeInfo, TypeRef, ClassInfo, BitfieldInfo, EnumInfo


class NamespaceInfo():
    # 初始化实例，registry 表示注册表，parent 表示父对象
    def __init__(self, registry: 'TypeRegistry', parent: 'NamespaceInfo'):
        # 注册表
        self.registry = registry
        # 父对象
        self.parent = parent
        # 命名空间
        self.namespaces = {}
        # 类型
        self.types = {}

    # 获取对象或文件的访问路径
    def get_path(self):
        return self.registry._ns_paths[self]

    # 命名空间从路径，path 表示对象或文件的访问路径，construct_if_missing 表示构造if缺失
    def ns_from_path(self, path: Tuple[str], construct_if_missing: bool):
        # 命名空间
        ns = self
        # 命名空间路径
        ns_path = self.registry._ns_paths[self]
        # 路径元素
        for path_elem in path:
            ns_path += (path_elem,)
            # 子项命名空间
            sub_ns = ns.namespaces.get(path_elem, None)
            if sub_ns is None:
                if construct_if_missing:
                    sub_ns = NamespaceInfo(self.registry, ns)
                    ns.namespaces[path_elem] = sub_ns
                    self.registry._ns_paths[sub_ns] = ns_path
                else:
                    return None
            ns = sub_ns
            # 对象或文件的访问路径
            path = path[1:]
        return ns

    # 添加类型，type 表示类型，py_val_type 为Python数值类型，py_ref_type 为Python参考类型
    def add_type(self, type: 'TypeInfo', py_val_type: Tuple[str] = None, py_ref_type: Tuple[str] = None):
        self.types[type.name] = type
        self.registry._type_parents[type] = self
        if not py_val_type is None:
            self.registry._py_val_type_names[type] = py_val_type
        if not py_ref_type is None:
            self.registry._py_ref_type_names[type] = py_ref_type

    # 获取类型，name 表示名称，kind 表示类别，construct_if_missing 表示构造if缺失
    def get_type(self, name: str, kind, construct_if_missing: bool):
        """
        Returns the specified direct subtype or None if the subtype is unknown.
        """
        # 类型
        type = self.types.get(name, None)

        if type is None:
            if construct_if_missing:
                type = kind.make_empty(name)
                self.add_type(type)
        elif (not kind is None) and (not isinstance(type, kind)):
            if construct_if_missing:
                raise Exception("{} cannot be redefined as a {} because it is already defined as a {}.".format(name, kind.label, type.label))
            else:
                raise Exception("{} is not a {}.".format(name, kind.label))

        return type
        


# 路径到名称，path 表示对象或文件的访问路径
def path_to_name(path):
    return '.'.join(path)
    #return ''.join(ns.name + ('.' if isinstance(ns, ClassInfo) else ':') for ns in path).rstrip('.:')

# 分割路径，name 表示名称
def split_path(name: str) -> Tuple[bool, Tuple[str]]:
    """
    Splits a type or namespace path of the form "io.fibreframework:Path.To.Type"
    into its components ('io', 'fibreframework', 'Path', 'To', 'Type').
    Returns a Tuple (global, path).
    """
    # ns_name 表示命名空间名称，colon 表示冒号，long_type_name 表示长类型名称
    ns_name, colon, long_type_name = name.rpartition(':')
    # 对象或文件的访问路径
    path = (
        *((ns_name,) if colon else ()),
        *(long_type_name.split('.') if long_type_name else ())
    )
    return bool(colon), path




class TypeNameRef(TypeRef):
    # 初始化实例，registry 表示注册表，scope 表示作用域，name 表示名称
    def __init__(self, registry, scope: List['NamespaceInfo'], name: str):
        # 注册表
        self.registry = registry
        # 作用域
        self.scope = scope
        # 名称
        self.name = name

    # 解析请求或完成异步操作
    def resolve(self):
        return self.registry.type_from_name(self.name, None, scope=self.scope)

class NotFoundException(Exception):
    # 初始化实例，registry 表示注册表，name 表示名称，scope 表示作用域
    def __init__(self, registry, name: Tuple[str], scope: List[Tuple[str]]):
        # 消息
        message = "No type \"{}\" found in {{{}}}.".format(
            path_to_name(name),
            # 对象或文件的访问路径
            ', '.join(path_to_name(path) for path in scope)
        )
        Exception.__init__(self, message)

class TypeRegistry():
    # 初始化实例
    def __init__(self):
        # 全局命名空间
        self.global_namespace = NamespaceInfo(self, None)
        # 类型父项
        self._type_parents = {}
        # 命名空间路径列表
        self._ns_paths = {self.global_namespace: ()}
        # Python参考类型名称列表
        self._py_ref_type_names = {} # maps TypeInfo objects to Python type paths
        # Python数值类型名称列表
        self._py_val_type_names = {} # maps TypeInfo objects to Python type paths

    # 命名空间从名称，ns_name 表示命名空间名称，scope 表示作用域
    def ns_from_name(self, ns_name: str, scope=[()]):
        if ns_name.startswith(':'):
            # 命名空间名称
            ns_name = ns_name[1:]
            # 作用域
            scope = [()]
        return self.ns_from_path(tuple(ns_name.split('.')), scope)

    # 命名空间从路径，ns_path 表示命名空间路径，scope 表示作用域
    def ns_from_path(self, ns_path: Tuple[str], scope=[()]):
        # 对象或文件的访问路径
        for path in scope:
            # 当前迭代的索引
            for i in range(len(path) + 1):
                # 部分路径
                partial_path = path[:(len(path)-i)]
                # 命名空间
                ns = self.global_namespace.ns_from_path(partial_path + ns_path, construct_if_missing=False)
                if not ns is None:
                    return ns

        raise NotFoundException(self, ns_path, scope)

    # 类型从名称，type_name 表示类型名称，kind 表示类别，scope 表示作用域
    def type_from_name(self, type_name: str, kind, scope=[()]):
        if type_name.startswith(':'):
            # 类型名称
            type_name = type_name[1:]
            # 作用域
            scope = [()]
        return self.type_from_path(tuple(type_name.split('.')), kind, scope)

    # 类型从路径，type_path 表示类型路径，kind 表示类别，scope 表示作用域
    def type_from_path(self, type_path: Tuple[str], kind, scope=[()]):
        # 命名空间路径
        ns_path = type_path[:-1]

        # 命名空间候选项
        ns_candidates = set()
        # 对象或文件的访问路径
        for path in scope:
            # 当前迭代的索引
            for i in range(len(path) + 1):
                # 部分路径
                partial_path = path[:(len(path)-i)]
                # 命名空间
                ns = self.global_namespace.ns_from_path(partial_path + ns_path, construct_if_missing=False)
                if not ns is None:
                    ns_candidates.add(ns)

        # 命名空间候选项
        for ns_candidate in ns_candidates:
            # 类型
            type = ns_candidate.get_type(type_path[-1], kind, construct_if_missing=False)
            if not type is None:
                return type

        raise NotFoundException(self, type_path, scope)

    # 获取类，name 表示名称，scope 表示作用域
    def get_class(self, name: str, scope=[()]) -> ClassInfo:
        """
        Returns the specified class.
        Raises an exception if the interface cannot be found.
        """
        return self.type_from_name(name, ClassInfo, scope)

    # 解析全部
    def resolve_all(self):
        """
        Resolves type references.
        This should be called after loading all files.
        """
        # 解析命名空间，ns 表示命名空间
        def resolve_ns(ns):
            # 子项命名空间
            for sub_ns in ns.namespaces.values():
                resolve_ns(sub_ns)
            # 命名空间中登记的类型
            for cls in [t for t in ns.types.values() if isinstance(t, ClassInfo)]:
                #cls.implements = [ref.resolve() for ref in cls.implements]
                # 属性
                for attr in cls.attributes:
                    attr.type = attr.type.resolve()
                # 待调用的函数
                for func in cls.functions:
                    # 参数
                    for arg in func.input_args:
                        arg.type = arg.type.resolve()
                    for arg in func.output_args:
                        arg.type = arg.type.resolve()
        resolve_ns(self.global_namespace)

    # 获取Python参考类型名称，decl_ns_path 表示声明命名空间路径，type 表示类型
    def get_py_ref_type_name(self, decl_ns_path: Tuple[str], type):
        # TODO: combine with get_py_val_type_name
        # 类型命名空间路径
        type_ns_path = self.get_containing_ns(type).get_path()

        # 获取Python全部命名空间名称，ns_path 表示命名空间路径
        def get_py_full_ns_name(ns_path):
            return (ns_path[0].replace('.', '_').lower(),) + ns_path[1:]

        # Python声明路径
        py_decl_path = get_py_full_ns_name(decl_ns_path)
        # Python类型路径
        py_type_path = self._py_ref_type_names.get(type, get_py_full_ns_name(type_ns_path) + (type.name,))

        while len(py_decl_path) > 0 and len(py_type_path) > 1 and py_decl_path[0] == py_type_path[0]:
            py_decl_path = py_decl_path[1:]
            py_type_path = py_type_path[1:]

        # 初值为 '.'.join(py_type_path)
        p = '.'.join(py_type_path)
        if isinstance(type, BitfieldInfo) or isinstance(type, EnumInfo):
            p = 'Property[' + p + ']'
        return p

    # 获取Python数值类型名称，decl_ns_path 表示声明命名空间路径，type 表示类型
    def get_py_val_type_name(self, decl_ns_path: Tuple[str], type):
        # TODO: combine with get_py_ref_type_name
        # 类型命名空间路径
        type_ns_path = self.get_containing_ns(type).get_path()

        # 获取Python全部命名空间名称，ns_path 表示命名空间路径
        def get_py_full_ns_name(ns_path):
            return (ns_path[0].replace('.', '_').lower(),) + ns_path[1:]

        # Python声明路径
        py_decl_path = get_py_full_ns_name(decl_ns_path)
        # Python类型路径
        py_type_path = self._py_val_type_names.get(type, get_py_full_ns_name(type_ns_path) + (type.name,))

        while len(py_decl_path) > 0 and len(py_type_path) > 1 and py_decl_path[0] == py_type_path[0]:
            py_decl_path = py_decl_path[1:]
            py_type_path = py_type_path[1:]

        return '.'.join(py_type_path)

    # 获取所属命名空间，type 表示类型
    def get_containing_ns(self, type):
        return self._type_parents[type]

