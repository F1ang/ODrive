
import json
import os
import tempfile
import fibre.libfibre
import odrive
from odrive.utils import OperationAbortedException, yes_no_prompt

# 对象到路径，root 表示根，obj 表示对象
def obj_to_path(root, obj):
    # 当前迭代的索引
    for k in dir(root):
        # 配置字典中当前键对应的值
        v = getattr(root, k)
        if not k.startswith('_') and isinstance(v, fibre.libfibre.RemoteObject):
            if v == obj:
                return k
            # 子路径
            subpath = obj_to_path(v, obj)
            if not subpath is None:
                return k + "." + subpath
    return None

# 构造键值映射，root 表示根，obj 表示对象，is_config_object 表示是否配置对象
def get_dict(root, obj, is_config_object):
    # 操作结果
    result = {}

    # 当前迭代的索引
    for k in dir(obj):
        # 配置字典中当前键对应的值
        v = getattr(obj, k)
        if k.startswith('_') and k.endswith('_property') and is_config_object:
            v = v.read()
            if isinstance(v, fibre.libfibre.RemoteObject):
                v = obj_to_path(root, v)
            result[k[1:-9]] = v
        elif not k.startswith('_') and isinstance(v, fibre.libfibre.RemoteObject):
            # 子项字典
            sub_dict = get_dict(root, v, (k == 'config') or is_config_object)
            if sub_dict != {}:
                result[k] = sub_dict

    return result

# 设置字典，obj 表示对象，path 表示对象或文件的访问路径，config_dict 表示配置字典
def set_dict(obj, path, config_dict):
    # 错误
    errors = []
    # k 表示当前字典项的键，v 表示配置字典中当前键对应的值
    for (k,v) in config_dict.items():
        # 名称
        name = path + ("." if path != "" else "") + k
        if not k in dir(obj):
            errors.append("Could not restore {}: property not found on device".format(name))
            continue
        if isinstance(v, dict):
            errors += set_dict(getattr(obj, k), name, v)
        else:
            try:
                # remote属性
                remote_attribute = getattr(obj, '_' + k + '_property')
                #if isinstance(v, str) and isinstance()
                remote_attribute.exchange(v)
            except Exception as ex:
                errors.append("Could not restore {}: {}".format(name, str(ex)))
    return errors

# 获取温度配置文件名，device 表示设备
def get_temp_config_filename(device):
    # 设备序列号
    serial_number = odrive.get_serial_number_str_sync(device)
    # 安全串口编号
    safe_serial_number = ''.join(filter(str.isalnum, serial_number))
    return os.path.join(tempfile.gettempdir(), 'odrive-config-{}.json'.format(safe_serial_number))

# 备份配置，device 表示设备，filename 表示文件名，logger 表示日志记录器
def backup_config(device, filename, logger):
    """
    Exports the configuration of an ODrive to a JSON file.
    If no file name is provided, the file is placed into a
    temporary directory.
    """

    if filename is None:
        # 文件名
        filename = get_temp_config_filename(device)

    logger.info("Saving configuration to {}...".format(filename))

    if os.path.exists(filename):
        if not yes_no_prompt("The file {} already exists. Do you want to override it?".format(filename), True):
            raise OperationAbortedException()

    # 数据
    data = get_dict(device, device, False)
    # 文件
    with open(filename, 'w') as file:
        json.dump(data, file)
    logger.info("Configuration saved.")

# 恢复配置，device 表示设备，filename 表示文件名，logger 表示日志记录器
def restore_config(device, filename, logger):
    """
    Restores the configuration stored in a file 
    """

    if filename is None:
        # 文件名
        filename = get_temp_config_filename(device)

    # 文件
    with open(filename) as file:
        # 数据
        data = json.load(file)

    logger.info("Restoring configuration from {}...".format(filename))
    # 错误
    errors = set_dict(device, "", data)

    # 错误
    for error in errors:
        logger.info(error)
    if errors:
        logger.warn("Some of the configuration could not be restored.")
    
    try:
        device.save_configuration()
    except fibre.libfibre.ObjectLostError:
        pass # Saving configuration makes the device reboot
    logger.info("Configuration restored.")
