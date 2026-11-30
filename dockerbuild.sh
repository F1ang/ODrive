#!/usr/bin/env bash
# 清理
function cleanup {
    echo "Removing previous build artifacts"
    rm -rf build/ Firmware/autogen Firmware/build Firmware/.tup
    docker rm odrive-build-cont
}

# 垃圾回收
function gc {
    cleanup
    docker rmi odrive-build-img
    docker image prune
}

# 构建
function build {
    cleanup

    echo "Building the build-environment image"
    docker build -t odrive-build-img .

    echo "Build in container"
    docker run -it -v $(pwd):/ODrive --name odrive-build-cont --user $(id -u)  odrive-build-img:latest 
}

# 用量
function usage {
    echo "usage: $0 (build | cleanup | gc)"
    echo
    echo "build   -- build in docker and extract the artifacts."
    echo "cleanup -- remove build artifacts from previous build"
    echo "gc      -- remove all build images and containers"
}

case $1 in
    build)
	build
	;;
    cleanup)
	cleanup
	;;
    gc)
	gc
	;;
    *)
	usage
	;;
esac
