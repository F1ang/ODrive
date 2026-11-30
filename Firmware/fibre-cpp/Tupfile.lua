
-- Projects that include fibre-cpp and also use tup can place a Tuprules.lua file
-- into their root directory with the line `no_libfibre = true` to prevent
-- libfibre from building.
if no_libfibre == true then
    return
end

tup.include('package.lua')

-- C编译选项
CFLAGS = {'-fPIC -std=c++11 -DFIBRE_COMPILE -Wall'}
-- 链接选项
LDFLAGS = {'-static-libstdc++'}


if tup.getconfig("CC") == "" then
    CXX = 'clang++'
    LINKER = 'clang++'
else
    CXX = tup.getconfig("CC")
    LINKER = tup.getconfig("CC")
end

-- 获取布尔值配置，name 表示名称，default 表示默认
function get_bool_config(name, default)
    if tup.getconfig(name) == "" then
        return default
    elseif tup.getconfig(name) == "true" then
        return true
    elseif tup.getconfig(name) == "false" then
        return false
    else
        error(name.." ("..tup.getconfig(name)..") must be 'true' or 'false'.")
    end
end

CFLAGS += tup.getconfig("CFLAGS")
LDFLAGS += tup.getconfig("LDFLAGS")
-- 调试
DEBUG = get_bool_config("DEBUG", true)
-- 严格
STRICT = get_bool_config("STRICT", false)

-- 状态机
machine = fibre_run_now(CXX..' -dumpmachine') -- works with both clang and GCC

-- 构建类型
BUILD_TYPE='-shared'

if string.find(machine, "x86_64.*%-linux%-.*") then
    outname = 'libfibre-linux-amd64.so'
    LDFLAGS += '-lpthread -Wl,--version-script=libfibre.version -Wl,--gc-sections'
    STRIP = not DEBUG
elseif string.find(machine, "arm.*%-linux%-.*") then
	outname = 'libfibre-linux-armhf.so'
    LDFLAGS += '-lpthread -Wl,--version-script=libfibre.version -Wl,--gc-sections'
    -- 去除
    STRIP = false
elseif string.find(machine, "x86_64.*-mingw.*") then
    outname = 'libfibre-windows-amd64.dll'
    LDFLAGS += '-lpthread -Wl,--version-script=libfibre.version'
    STRIP = not DEBUG
elseif string.find(machine, "x86_64.*-apple-.*") then
    outname = 'libfibre-macos-x86.dylib'
    STRIP = false
elseif string.find(machine, "wasm.*") then
    outname = 'libfibre-wasm.js'
    STRIP = false
    BUILD_TYPE = ''
else
    error('unknown machine identifier '..machine)
end

LDFLAGS += BUILD_TYPE

if DEBUG then
    CFLAGS += '-O1 -g'
else
    CFLAGS += '-O3' -- TODO: add back -lfto
end

if STRICT then
    CFLAGS += '-Werror'
end

-- 编译，src_file 表示来源文件
function compile(src_file)
    obj_file = 'build/'..tup.file(src_file)..'.o'
    tup.frule{
        inputs={src_file},
        command='^co^ '..CXX..' -c %f '..tostring(CFLAGS)..' -o %o',
        outputs={obj_file}
    }
    return obj_file
end

-- 包
pkg = get_fibre_package({
    -- 启用服务端
    enable_server=false,
    -- 启用客户端
    enable_client=true,
    -- 启用tcp服务端后端
    enable_tcp_server_backend=get_bool_config("ENABLE_TCP_SERVER_BACKEND", true),
    -- 启用tcp客户端后端
    enable_tcp_client_backend=get_bool_config("ENABLE_TCP_CLIENT_BACKEND", true),
    -- 启用libusb后端
    enable_libusb_backend=get_bool_config("ENABLE_LIBUSB_BACKEND", true),
    -- allow堆
    allow_heap=true,
    -- 软件包配置
    pkgconf=(tup.getconfig("USE_PKGCONF") != "") and tup.getconfig("USE_PKGCONF") or nil
})

CFLAGS += pkg.cflags
LDFLAGS += pkg.ldflags

-- 包含目录
for _, inc in pairs(pkg.include_dirs) do
    CFLAGS += '-I./'..inc
end

-- 来源文件
for _, src_file in pairs(pkg.code_files) do
    object_files += compile(src_file)
end
object_files += compile('libfibre.cpp')

-- 输出名称
outname = 'build/'..outname

if not STRIP then
    compile_outname=outname
else
    compile_outname=outname..'.fat'
end

if tup.ext(outname) == 'js' then
    extra_outputs = {tup.base(compile_outname)..'.wasm'}
else
    extra_outputs = {}
end

tup.frule{
    inputs=object_files,
    command='^c^ '..LINKER..' %f '..tostring(CFLAGS)..' '..tostring(LDFLAGS)..' -o %o',
    outputs={compile_outname, extra_outputs=extra_outputs}
}

if STRIP then
    tup.frule{
        inputs={compile_outname},
        command='strip --strip-all --discard-all %f -o %o',
        outputs={outname}
    }
end

if string.find(machine, "x86_64.*-apple-.*") then
    tup.frule{
        inputs=outname,
        command='^c^ chmod 644 %f',
    }
end