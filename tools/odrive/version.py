
import re
import subprocess
import os
import sys
import platform

# 版本字符串到元组，version_string 表示版本字符串
def version_str_to_tuple(version_string):
    """
    Converts a version string to a tuple of the form
    (major, minor, revision, prerelease)

    Example: "fw-v0.3.6-23" => (0, 3, 6, True)

    If version_string does not match the pattern above, this function throws an
    Exception.
    """
    # 正则表达式
    regex=r'.*v([0-9]+)\.([0-9]+)\.([0-9]+)(.*)'
    if not re.match(regex, version_string):
        raise Exception()
    return (int(re.sub(regex, r"\1", version_string)),
            int(re.sub(regex, r"\2", version_string)),
            int(re.sub(regex, r"\3", version_string)),
            (re.sub(regex, r"\4", version_string) != ""))


# 获取版本从Git
def get_version_from_git():
    # 脚本方向
    script_dir = os.path.dirname(os.path.realpath(__file__))
    try:
        # Determine the current git commit version
        # Git标签
        git_tag = subprocess.check_output(["git", "describe", "--always", "--tags", "--match=*fw*", "--dirty=*"],
            cwd=script_dir)
        git_tag = git_tag.decode(sys.stdout.encoding or 'ascii').rstrip('\n')

        # major 表示主版本，minor 表示次版本，revision 表示修订号，is_prerelease 表示是否预发布
        (major, minor, revision, is_prerelease) = version_str_to_tuple(git_tag)

        # if is_prerelease:
        #     revision += 1
        return git_tag, major, minor, revision, is_prerelease

    except Exception as ex:
        print(ex)
        return "[unknown version]", 0, 0, 0, 1

# 获取版本字符串，git_only 为Git仅，is_post_release 表示是否post释放，bump_rev 表示增加反向
# release_override 表示释放覆盖
def get_version_str(git_only=False, is_post_release=False, bump_rev=False, release_override=False):
    """
    Returns the versions of the tools
    If git_only is true, the version.txt file is ignored even
    if it is present.
    """
    # 脚本方向
    script_dir = os.path.dirname(os.path.realpath(__file__))

    # Try to read the version.txt file that is generated during
    # the packaging step
    # 版本文件路径
    version_file_path = os.path.join(script_dir, 'version.txt')
    if os.path.exists(version_file_path) and git_only == False:
        # 版本文件
        with open(version_file_path) as version_file:
            return version_file.readline().rstrip('\n')
    
    # major 表示主版本，minor 表示次版本，revision 表示修订号，unreleased 表示未发布
    _, major, minor, revision, unreleased = get_version_from_git()
    if bump_rev:
        revision += 1
    # 版本
    version = '{}.{}.{}'.format(major, minor, revision)
    if is_post_release:
        version += ".post"
    elif not release_override and unreleased:
        version += ".dev"
    return version

if __name__ == '__main__':
    import argparse
    # 解析器
    parser = argparse.ArgumentParser(description='Version Dump\n')
    parser.add_argument("--output", type=argparse.FileType('w'), default='-',
                        help="C header output file")
    
    # 参数
    args = parser.parse_args()

    # git_name 为Git名称，major 表示主版本，minor 表示次版本，revision 表示修订号
    # unreleased 表示未发布
    git_name, major, minor, revision, unreleased = get_version_from_git()
    print('Firmware version {}.{}.{}{} ({})'.format(
        major, minor, revision, '-dev' if unreleased else '',
        git_name))
    #args.output.write('const unsigned char fw_version = "{}"\n'.format(git_name))
    args.output.write('const unsigned char fw_version_major_ = {};\n'.format(major))
    args.output.write('const unsigned char fw_version_minor_ = {};\n'.format(minor))
    args.output.write('const unsigned char fw_version_revision_ = {};\n'.format(revision))
    args.output.write('const unsigned char fw_version_unreleased_ = {};\n'.format(1 if unreleased else 0))

# 初始化udev规则，logger 表示日志记录器
def setup_udev_rules(logger):
  if platform.system() != 'Linux':
      if logger: logger.error("This command only makes sense on Linux")
      return
  if os.getuid() != 0:
      if logger: logger.warn("you should run this as root, otherwise it will probably not work")
  # 文件
  with open('/etc/udev/rules.d/91-odrive.rules', 'w') as file:
      file.write('SUBSYSTEM=="usb", ATTR{idVendor}=="1209", ATTR{idProduct}=="0d3[0-9]", MODE="0666", ENV{ID_MM_DEVICE_IGNORE}="1"\n')
      file.write('SUBSYSTEM=="usb", ATTR{idVendor}=="0483", ATTR{idProduct}=="df11", MODE="0666"\n')
  subprocess.check_call(["udevadm", "control", "--reload-rules"])
  subprocess.check_call(["udevadm", "trigger"])
  if logger: logger.info('udev rules configured successfully')
