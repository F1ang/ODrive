#!/bin/bash
set -euo pipefail

# Usage: download_deb_pkg destination-dir url
# 下载deb包
function download_deb_pkg() {
    mkdir -p third_party
    # 依赖包内容的目标目录
    dir="$1"
    # 资源或服务的访问地址
    url="$2"
    # 从下载地址提取出的本地文件名
    file="$(sed 's|^.*/\([^/]*\)$|\1|' <<< "$url")"

    pushd third_party > /dev/null
    if ! [ -f "${file}" ]; then
        wget "${url}"
    fi
    if ! [ -d "${dir}/usr" ]; then
        ar x "${file}" "data.tar.xz"
        mkdir -p "${dir}"
        tar -xvf "data.tar.xz" -C "${dir}"
    fi
    popd > /dev/null
}

# Usage: compile_libusb arch-name arch
# 编译libusb
function compile_libusb() {
    # 架构名称
    arch_name="$1"
    # 架构
    arch="$2"
    # libusb版本
    libusb_version=1.0.23

    pushd third_party > /dev/null
    if ! [ -f "libusb-${libusb_version}.tar.bz2" ]; then
        wget "https://github.com/libusb/libusb/releases/download/v${libusb_version}/libusb-${libusb_version}.tar.bz2"
    fi
    if ! [ -d "libusb-${libusb_version}" ]; then
        tar -xvf "libusb-${libusb_version}.tar.bz2"
    fi

    mkdir -p "libusb-${libusb_version}/build-${arch_name}"
    pushd "libusb-${libusb_version}/build-${arch_name}" > /dev/null
    unset LDFLAGS
    if ! [ -f "libusb/.libs/libusb-1.0.a" ]; then
        ../configure --host="$arch" \
                    --enable-static \
                    --prefix=/opt/osxcross/ \
                    --disable-dependency-tracking
        # They broke parallel building in libusb 1.20
        make
    fi
    popd > /dev/null
    popd > /dev/null
}

# 补丁macossdk
function patch_macos_sdk() {
    # Link are broken:
    # …ions/Current/Headers $ ls -l IOReturn.h 
    # lrwxrwxrwx 1 root root 189 Dec 26  2019 IOReturn.h -> Users/phracker/Documents/Xcode-beta.app/Contents/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/System/Library/Frameworks/Kernel.framework/Versions/A/Headers/IOKit/IOReturn.h
    # Fix with:
    # sudo ln -sf /opt/osxcross/SDK/MacOSX10.13.sdk/System/Library/Frameworks/Kernel.framework/Versions/A/Headers/IOKit/IOReturn.h IOReturn.h

    # oldprefix参数
    oldprefix="Users/phracker/Documents/Xcode-beta.app/Contents/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk"
    # newprefix参数
    newprefix="/opt/osxcross/SDK/MacOSX10.13.sdk"
    # shell拆分输入字段时使用的分隔符
    while IFS= read -r link; do
        # 目标
        destination="$(readlink "$link")"
        # 裁剪后目标
        pruned_destination="${destination#"$oldprefix"}"
        if [ "${oldprefix}${pruned_destination}" == "${destination}" ]; then
            sudo mv -T "${newprefix}${pruned_destination}" "$link"
        fi
    done <<< "$(find /opt/osxcross/SDK/MacOSX10.13.sdk/System/Library/Frameworks/IOKit.framework -xtype l)"
}

# 命令
cmd="$1"
shift
case "$cmd" in
    download_deb_pkg) download_deb_pkg $@ ;;
    compile_libusb) compile_libusb $@ ;;
    patch_macos_sdk) patch_macos_sdk $@ ;;
    *) echo "unknown command" && false ;;
esac
