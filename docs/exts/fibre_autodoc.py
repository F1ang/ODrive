
from docutils import nodes
from docutils.nodes import Element, Node
from docutils.parsers.rst import Directive, directives
from docutils.statemachine import StringList
import os
import re
from sphinx import addnodes
from sphinx.application import Sphinx
from sphinx.util.docutils import SphinxDirective, switch_source_input

# from sphinx.util.typing import OptionSpec     # not present in windows/pip3 sphinx install
from typing import Dict, Callable, Any, Tuple   # needed to recreate OptionSpec
# 选项描述
OptionSpec = Dict[str, Callable[[str], Any]]    # sphinx.util.typing.OptionSpec from GitHub

import sys
from typing import List

sys.path.append(os.path.abspath('../tools/fibre-tools'))
import interface_parser
import type_registry


# 加载文件，name 表示名称，state 表示状态
def load_file(name, state):
    state.document.settings.record_dependencies.add(name)

# 添加缩进，lines 表示各行，indent_depth 表示缩进深度
def add_indent(lines: List[str], indent_depth=1):
    # 待添加缩进的一行文本
    return [('   ' * indent_depth + l) for l in lines]

# 格式文档字符串，obj 表示对象，indent_depth 表示缩进深度
def format_docstring(obj, indent_depth=1):
    return [
        *(['', *add_indent(obj.brief.split('\n'), indent_depth)] if obj.brief else []),
        *(['', *add_indent(obj.doc.split('\n'), indent_depth)] if obj.doc else []),
    ]

class Documenter():
    pass

class MethodDocumenter(Documenter):
    # 对象类型
    objtype = 'method'
    
    #def load_object(self, registry, name: str):
    #    return registry.get_method(name)

    @staticmethod
    # 生成，registry 表示注册表，decl_ns_path 表示声明命名空间路径，method 表示正在处理的方法定义
    def generate(registry, decl_ns_path, method):
        # in_str 为in字符串，arg 表示参数
        in_str = ', '.join(arg.name for arg in method.input_args)
        if len(method.output_args) == 0:
            # 输出字符串
            out_str = ''
        elif len(method.output_args) == 1:
            out_str = ' -> ' + registry.get_py_val_type_name(decl_ns_path, method.output_args[0].type)
        else:
            out_str = ' -> tuple[' + ', '.join(registry.get_py_val_type_name(decl_ns_path, arg.type) for arg in method.output_args) + ']'

        return [
            '',
            '.. py:method:: ' + method.name + '(' + in_str + ')' + out_str,
            *(format_docstring(method, indent_depth=1)),
            '',
            *(('   :param ' + registry.get_py_val_type_name(decl_ns_path, arg.type) + ' ' + arg.name + ':' + (' ' + arg.doc if arg.doc else '')) for arg in method.input_args),
            '',
        ]

class AttributeDocumenter(Documenter):
    # 对象类型
    objtype = 'attribute'

    @staticmethod
    # 生成，registry 表示注册表，decl_ns_path 表示声明命名空间路径，attr 表示属性
    def generate(registry, decl_ns_path, attr):
        return [
            '',
            '.. py:attribute:: ' + attr.name,
            '   :type: ' + registry.get_py_ref_type_name(decl_ns_path, attr.type),
            *(format_docstring(attr, indent_depth=1)),
            ''
        ]

class EnumDocumenter(Documenter):
    # 对象类型
    objtype = 'enum'
    
    @staticmethod
    # 生成，registry 表示注册表，decl_ns_path 表示声明命名空间路径，enum 表示枚举，options 表示选项
    def generate(registry, decl_ns_path, enum, options):
        # 各行
        lines = [
            '',
            '.. py:class:: ' + registry.get_py_val_type_name(decl_ns_path, enum),
            ''
        ]

        # 枚举项
        for enumerator in enum.enumerators:
            lines += [
                '',
                '   .. py:attribute:: ' + enumerator.name,
                '      :value: {} (0x{:X})'.format(enumerator.value, enumerator.value),
                *(format_docstring(enumerator, indent_depth=2)),
                ''
            ]

        return lines

class BitfieldDocumenter(Documenter):
    # 对象类型
    objtype = 'bitfield'
    
    @staticmethod
    # 生成，registry 表示注册表，decl_ns_path 表示声明命名空间路径，bitfield 表示以位表示各个标志的字段
    # options 表示选项
    def generate(registry, decl_ns_path, bitfield, options):
        # 各行
        lines = [
            '',
            '.. py:class:: ' + registry.get_py_val_type_name(decl_ns_path, bitfield),
            ''
        ]

        # 标志
        for flag in bitfield.flags:
            lines += [
                '',
                '   .. py:attribute:: ' + flag.name,
                '      :value: {} (0x{:X})'.format(1 << flag.bit, 1 << flag.bit),
                *(format_docstring(flag, indent_depth=2)),
                ''
            ]

        return lines

class ClassDocumenter(Documenter):
    # 对象类型
    objtype = 'class'
    
    @staticmethod
    # 加载对象，registry 表示注册表，name 表示名称
    def load_object(registry, name: str):
        cls = registry.get_class(name)
        return registry.get_containing_ns(cls), cls

    @staticmethod
    # 生成，registry 表示注册表，decl_ns_path 表示声明命名空间路径，options 表示选项
    def generate(registry, decl_ns_path, cls, options):
        # 各行
        lines = [
            '',
            '.. py:class:: ' + registry.get_py_ref_type_name(decl_ns_path, cls),
            ''
        ]

        # 子项声明命名空间路径
        sub_decl_ns_path = registry.get_containing_ns(cls).get_path()[:2]

        # 正在处理的方法定义
        for method in cls.functions:
            lines += add_indent(MethodDocumenter().generate(registry, sub_decl_ns_path, method))

        # 属性
        for attr in cls.attributes:
            lines += add_indent(AttributeDocumenter().generate(registry, sub_decl_ns_path, attr))

        return lines

class NamespaceDocumenter(Documenter):
    # 对象类型
    objtype = 'namespace'
    
    @staticmethod
    # 加载对象，registry 表示注册表，name 表示名称
    def load_object(registry, name: str):
        # 命名空间
        ns = registry.ns_from_name(name)
        return ns, ns

    @staticmethod
    # 生成，registry 表示注册表，decl_ns_path 表示声明命名空间路径，ns 表示命名空间，options 表示选项
    def generate(registry, decl_ns_path, ns, options):
        # 各行
        lines = []

        # 子类型
        for subtype in ns.types.values():
            if isinstance(subtype, interface_parser.EnumInfo) and ('enums' in options):
                lines += EnumDocumenter().generate(registry, decl_ns_path, subtype, options)
            elif isinstance(subtype, interface_parser.BitfieldInfo) and ('bitfields' in options):
                lines += BitfieldDocumenter().generate(registry, decl_ns_path, subtype, options)
            elif isinstance(subtype, interface_parser.ClassInfo) and ('classes' in options):
                lines += ClassDocumenter().generate(registry, decl_ns_path, subtype, options)
            else:
                raise Exception("Don't know how to document {} type".format(type(subtype)))

        if 'namespaces' in options:
            # 子项命名空间
            for sub_ns in ns.namespaces.values():
                lines += NamespaceDocumenter().generate(registry, decl_ns_path, sub_ns, options)

        return lines




# documenter列表
documenter_list = [
    BitfieldDocumenter,
    EnumDocumenter,
    ClassDocumenter,
    NamespaceDocumenter,
]
# documenters 表示文档生成器，d 表示文档生成器
documenters = {d.objtype: d for d in documenter_list}


class FibredocDirective(SphinxDirective):
    """
    Analogous to Sphinx autodoc class `AutodocDirective`.
    """
    # 必需参数列表
    required_arguments = 1
    # 可选参数列表
    optional_arguments = 0
    # 选项描述
    option_spec: OptionSpec = {
        'bitfields': directives.flag,
        'enums': directives.flag,
        'classes': directives.flag,
        'namespaces': directives.flag,
    }

    # 运行
    def run(self) -> List[Node]:
        # look up target Documenter
        # 对象类型
        objtype = self.name[5:]  # strip prefix (fibre-).
        # 取自 documenters[objtype]
        documenter = documenters[objtype]()

        # 注册表
        registry = self.env.app.fibre_registry
        
        # 文件
        for file in self.config.fibre_interface_files:
            self.env.note_dependency(file)

        # decl_ns 表示声明命名空间，obj 表示对象
        decl_ns, obj = documenter.load_object(registry, self.arguments[0])
        # 各行
        lines = documenter.generate(registry, decl_ns.get_path()[:2], obj, self.options)

        # 结果rest
        result_rest = StringList()
        # 行
        for line in lines:
            result_rest.append(line, 'fibre autogen output', 0)

        #print("reST output: ", result_rest)
        
        # Parse nested reST
        with switch_source_input(self.state, result_rest):
            # 节点
            node = nodes.paragraph()
            node.document = self.state.document
            self.state.nested_parse(result_rest, 0, node)
            return node.children

class fibresummary_toc(nodes.comment):
    pass

# 自动摘要toc访问HTML，node 表示节点
def autosummary_toc_visit_html(self: nodes.NodeVisitor, node: fibresummary_toc) -> None:
    """Hide autosummary toctree list in HTML output."""
    raise nodes.SkipNode

# 自动摘要空操作，node 表示节点
def autosummary_noop(self: nodes.NodeVisitor, node: Node) -> None:
    pass

class FibresummaryDirective(SphinxDirective):
    # 必需参数列表
    required_arguments = 1
    # 可选参数列表
    optional_arguments = 0
    # 选项描述
    option_spec: OptionSpec = {
        'caption': directives.unchanged_required,
    }

    # 运行
    def run(self) -> List[Node]:
        # 节点
        nodes = [] # TODO: generate table

        # 文档名
        docnames = ['fibre_types/' + self.arguments[0].replace('.', '_')]

        # 取自 addnodes.toctree()
        tocnode = addnodes.toctree()
        tocnode['includefiles'] = docnames
        # 文档名称
        tocnode['entries'] = [(None, docn) for docn in docnames]
        tocnode['maxdepth'] = -1
        tocnode['glob'] = None
        tocnode['caption'] = self.options.get('caption')

        nodes.append(fibresummary_toc('', '', tocnode))
        return nodes

# 加载YAML文件列表，app 表示应用，config 表示配置
def load_yaml_files(app, config):
    # 注册表
    registry = type_registry.TypeRegistry()
    # 加载器
    loader = interface_parser.Loader(registry)

    # 文件
    for file in config.fibre_interface_files:
        loader.load_from_yaml_file(file)

    registry.resolve_all()

    app.fibre_registry = registry

# 生成桩函数文件，app 表示应用，ns_path 表示命名空间路径，filename 表示文件名，deep 表示是否递归处理嵌套内容
def generate_stub_file(app: Sphinx, ns_path: Tuple[str], filename: str, deep: bool):
    # 标题
    title = '.'.join(ns_path[2:]) + " Reference"

    # 各行
    lines = [
        title,
        "=" * len(title),
    ]

    # 父对象命名空间
    parent_ns = app.fibre_registry.global_namespace.ns_from_path(ns_path[:-1], construct_if_missing=False)
    if not parent_ns is None:
        # 类型
        type = parent_ns.get_type(ns_path[-1], kind=None, construct_if_missing=False)
        if not type is None:
            lines.extend([
                "",
                ".. fibreclass:: " + '.'.join(ns_path),
                "",
            ])

    #import ipdb; ipdb.set_trace()
    # 命名空间
    ns = app.fibre_registry.global_namespace.ns_from_path(ns_path, construct_if_missing=False)
    if not ns is None:
        lines.extend([
            "",
            ".. fibrenamespace:: " + '.'.join(ns_path),
            "   :bitfields:",
            "   :enums:",
            "   :classes:",
            "   :namespaces:",
            "",
        ])


    # 内容
    content = '\n'.join(lines)

    if os.path.isfile(filename):
        with open(filename) as fp:
            # 原有内容
            old_content = fp.read()
        if content == old_content:
            return False

    # 打开的文件对象
    with open(filename, 'w') as fp:
        fp.write(content)
    return True
        

# 查找自动摘要in各行，lines 表示各行，filename 表示文件名
def find_autosummary_in_lines(lines, filename):
    """
    Inspired by find_autosummary_in_lines in the autosummary extension
    """
    # 自动摘要re
    autosummary_re = re.compile(r'^(\s*)\.\.\s+fibreautosummary::\s*([A-Za-z0-9_.:]+)\s*$')

    # 已记录
    documented = []
    # 行
    for line in lines:
        # 取自 autosummary_re.match(line)
        m = autosummary_re.match(line)
        if m:
            # indent 表示缩进，name 表示名称
            indent, name = m.groups()
            # 对象或文件的访问路径
            path = os.path.join(os.path.dirname(filename), 'fibre_types')
            documented.append((path, tuple(name.split('.'))))

    return documented

# 生成桩函数文件列表，app 表示应用
def generate_stub_files(app: Sphinx):
    """
    Inspired by process_generate_options in the autosummary extension.
    """
    # 环境
    env = app.builder.env
    # genfiles 为genfiles参数，x 为Sphinx发现的文档名
    genfiles = [env.doc2path(x, base=None) for x in env.found_docs
                if os.path.isfile(env.doc2path(x))]

    # read
    # 已记录
    documented = []
    # 文件名
    for filename in genfiles:
        # 打开的文档文件
        with open(filename, encoding='utf-8', errors='ignore') as f:
            # 各行
            lines = f.read().splitlines()
            documented.extend(find_autosummary_in_lines(lines, filename=filename))

    # write
    # out_dir 表示输出方向，ns_name 表示命名空间名称
    for out_dir, ns_name in documented:
        os.makedirs(out_dir, exist_ok=True)
        # 输出文件
        out_file = os.path.join(out_dir, '_'.join(ns_name) + '.rst')
        generate_stub_file(app, ns_name, out_file, True)


# 初始化Fibreautodoc，app 表示应用
def setup(app):
    app.add_node(fibresummary_toc,
                 html=(autosummary_toc_visit_html, autosummary_noop),
                 latex=(autosummary_noop, autosummary_noop),
                 text=(autosummary_noop, autosummary_noop),
                 man=(autosummary_noop, autosummary_noop),
                 texinfo=(autosummary_noop, autosummary_noop))

    app.add_config_value('fibre_interface_files', [], 'html')
    
    # 文档生成器
    for d in documenter_list:
        app.add_directive('fibre' + d.objtype, FibredocDirective)
    app.add_directive('fibreautosummary', FibresummaryDirective)
    
    app.connect('config-inited', load_yaml_files)
    app.connect('builder-inited', generate_stub_files)

    return {
        'version': '0.1',
        'parallel_read_safe': False, # global state: loaded interfaces
        'parallel_write_safe': True,
    }
