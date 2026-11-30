import sys
import flask
import os
from flask import make_response, request, jsonify, session
from flask_socketio import SocketIO, send, emit
from flask_cors import CORS
from engineio.payload import Payload
import json
import time
import argparse
import logging
import math
import traceback

# interface for odrive GUI to get data from odrivetool

# Flush stdout by default
# Source:
# https://stackoverflow.com/questions/230751/how-to-flush-output-of-python-print
# 原有打印
old_print = print
# 打印，args 表示参数，kwargs 表示关键字参数
def print(*args, **kwargs):
    kwargs.pop('flush', False)
    old_print(*args, **kwargs)
    # 文件
    file = kwargs.get('file', sys.stdout)
    file.flush() if file is not None else sys.stdout.flush()

# 应用
app = flask.Flask(__name__)
# disable logging, very noisy!
# 日志
log = logging.getLogger('werkzeug')
log.disabled = True
app.config['SECRET_KEY'] = 'secret'
app.config.update(
    SESSION_COOKIE_SECURE=True,
    SESSION_COOKIE_HTTPONLY=True,
    SESSION_COOKIE_SAMESITE='None'
)
CORS(app, support_credentials=True)
Payload.max_decode_packets = 500
# 与后端通信的Socket.IO接口
socketio = SocketIO(app, cors_allowed_origins="*", async_mode = "threading")

#def get_odrive():
#    globals()['odrives'] = []
#    globals()['odrives'].append(odrive.find_any())
#    globals()['odrives'][0].__channel__._channel_broken.subscribe(lambda: handle_disconnect())
#    print("odrives found")
#    socketio.emit('odrive-found')

# 已发现设备，device 表示设备
async def discovered_device(device):
    # when device is discovered, add it to list of serial numbers and global odrive list
    # shamelessly lifted from odrive python package
    # 设备序列号
    serial_number = await odrive.get_serial_number_str(device)
    if serial_number in globals()['discovered_devices']:
        # 索引
        index = globals()['discovered_devices'].index(serial_number)
    else:
        globals()['discovered_devices'].append(serial_number)
        index = len(globals()['discovered_devices']) - 1
    # 设备名称
    odrive_name = "odrive" + str(index)

    # add to list of odrives
    while globals()['inUse']:
        time.sleep(0.1)
    globals()['odrives'][odrive_name] = device
    globals()['odrives_status'][odrive_name] = True
    print("Found " + str(serial_number))
    # 键
    print("odrive list: " + str([key for key in globals()['odrives'].keys()]))
    # tell GUI the status of known ODrives (previously connected and then disconnected ODrives will be "False")
    socketio.emit('odrives-status', json.dumps(globals()['odrives_status']))
    # triggers a getODrives socketio message
    socketio.emit('odrive-found')

# 启动发现
def start_discovery():
    print("starting disco loop...")
    # 日志
    log = fibre.Logger(verbose = False)

    # 通信域
    domain = fibre.Domain("usb:idVendor=0x1209,idProduct=0x0D32,bInterfaceClass=0,bInterfaceSubClass=1,bInterfaceProtocol=0")
    domain = domain.__enter__()
    # 发现
    discovery = domain.run_discovery(discovered_device)

# 处理断开，odrive_name 表示设备名称
def handle_disconnect(odrive_name):
    print("lost odrive")
    globals()['odrives_status'][odrive_name] = False
    # emit the whole list of odrive statuses
    # in the GUI, mark and use status as ODrive state.
    socketio.emit('odrives-status', json.dumps(globals()['odrives_status']))

@socketio.on('findODrives')
# 获取ODrives，message 表示消息
def getODrives(message):
    print("looking for odrive")
    start_discovery()

@socketio.on('enableSampling')
# 启用采样，message 表示消息
def enableSampling(message):
    print("sampling enabled")
    session['samplingEnabled'] = True
    emit('samplingEnabled')

@socketio.on('stopSampling')
# 停止采样，message 表示消息
def stopSampling(message):
    session['samplingEnabled'] = False
    emit('samplingDisabled')

@socketio.on('sampledVarNames')
# 已采样变量名称列表，message 表示消息
def sampledVarNames(message):
    session['sampledVars'] = message
    print(session['sampledVars'])
    
@socketio.on('startSampling')
# 发送样本，message 表示消息
def sendSamples(message):
    print(session['samplingEnabled'])
    while session['samplingEnabled']:
        emit('sampledData', json.dumps(getSampledData(session['sampledVars'])))
        time.sleep(0.02)

@socketio.on('message')
# 处理消息，message 表示消息
def handle_message(message):
    print(message)
    emit('response', 'hello from server!')

@socketio.on('getODrives')
# 获取可访问的ODrive设备集合，data 表示数据
def get_odrives(data):
    # spinlock
    while globals()['inUse']:
        time.sleep(0.1)

    globals()['inUse'] = True
    # ODrive字典
    odriveDict = {}
    #for (index, odrv) in enumerate(globals()['odrives']):
    #    odriveDict["odrive" + str(index)] = dictFromRO(odrv)
    # 键
    for key in globals()['odrives_status'].keys():
        if globals()['odrives_status'][key] == True:
            odriveDict[key] = dictFromRO(globals()['odrives'][key])
    globals()['inUse'] = False
    emit('odrives', json.dumps(odriveDict))

@socketio.on('getProperty')
# 获取属性，message 表示消息
def get_property(message):
    # message is dict natively
    # will be {"path": "odriveX.axisY.blah.blah"}
    while globals()['inUse']:
        time.sleep(0.1)
    if globals()['odrives_status'][message["path"].split('.')[0]]:
        globals()['inUse'] = True
        # 数值
        val = getVal(globals()['odrives'], message["path"].split('.'))
        globals()['inUse'] = False
        emit('ODriveProperty', json.dumps({"path": message["path"], "val": val}))

@socketio.on('setProperty')
# 设置属性，message 表示消息
def set_property(message):
    # message is {"path":, "val":, "type":}
    while globals()['inUse']:
        time.sleep(0.1)
    globals()['inUse'] = True
    print("From setProperty event handler: " + str(message))
    postVal(globals()['odrives'], message["path"].split('.'), message["val"], message["type"])
    # 数值
    val = getVal(globals()['odrives'], message["path"].split('.'))
    globals()['inUse'] = False
    emit('ODriveProperty', json.dumps({"path": message["path"], "val": val}))

@socketio.on('callFunction')
# 调用函数，message 表示消息
def call_function(message):
    # message is {"path"}, no args yet (do we know which functions accept arguments from the odrive tree directly?)
    while globals()['inUse']:
        time.sleep(0.1)
    print("From callFunction event handler: " + str(message))
    globals()['inUse'] = True
    callFunc(globals()['odrives'], message["path"].split('.'))
    globals()['inUse'] = False

@app.route('/', methods=['GET'])
# 主目录
def home():
    return "<h1>ODrive GUI Server</h1>"

# 字典从只读，RO 表示只读
def dictFromRO(RO):
    # create dict from an odrive RemoteObject that's suitable for sending as JSON
    # 返回字典
    returnDict = {}

    # 键
    for key in dir(RO):
        # 取自 getattr(RO, key)
        v = getattr(RO, key)
        if not key.startswith('_') and isinstance(v, fibre.libfibre.RemoteObject):
            # recurse
            returnDict[key] = dictFromRO(v)
        
        elif key.startswith('_') and key.endswith('_property'):
            # grab value of that property
            # indicate if this property can be written or not
            # 数值
            val = str(v.read())
            # 类型
            _type = str(v.read._outputs[0][1])
            if val == "inf":
                val = "Infinity"
                _type = "str"
            elif val == "-inf":
                val = "-Infinity"
                _type = "str"
            returnDict[key[1:-9]] = {"val": val,
                               "readonly": not hasattr(v, 'exchange'),
                               "type": _type}
        elif not key.startswith('_') and hasattr(v, '__call__'):
            # this is a function - do nothing for now.
            print('found a function!',key)
            returnDict[key] = "function"

    return returnDict

# post数值，odrives 表示可访问的ODrive设备集合，keyList 表示用于逐层访问对象的键序列，value 表示值
# argType 表示参数类型
def postVal(odrives, keyList, value, argType):
    # expect a list of keys in the form of ["key1", "key2", "keyN"]
    # "key1" will be "odriveN"
    # like this: postVal(odrives, ["odrive0","axis0","config","calibration_lockin","accel"], 17.0)
    try:
        # ODrive设备对象
        odrv = keyList.pop(0)
        # 只读
        RO = odrives[odrv]
        keyList[-1] = '_' + keyList[-1] + '_property'
        # 键
        for key in keyList:
            RO = getattr(RO, key)
        if argType == "number":
            RO.exchange(float(value))
        elif argType == "boolean":
            RO.exchange(value)
        elif argType == "string":
            if value == "Infinity":
                RO.exchange(math.inf)
            elif value == "-Infinity":
                RO.exchange(-math.inf)
        else:
            pass # dont support that type yet
    except fibre.ObjectLostError:
        handle_disconnect(odrv)
    except Exception as ex:
        print("exception in postVal: ", traceback.format_exc())

# 获取数值，odrives 表示可访问的ODrive设备集合，keyList 表示用于逐层访问对象的键序列
def getVal(odrives, keyList):
    try:
        # ODrive设备对象
        odrv = keyList.pop(0)
        # 只读
        RO = odrives[odrv]
        keyList[-1] = '_' + keyList[-1] + '_property'
        # 键
        for key in keyList:
            RO = getattr(RO, key)
        # 返回值数值
        retVal = RO.read()
        if retVal == math.inf:
            retVal = "Infinity"
        elif retVal == -math.inf:
            retVal = "-Infinity"
        return retVal
    except fibre.ObjectLostError:
        handle_disconnect(odrv)
    except Exception as ex:
        print("exception in getVal: ", traceback.format_exc())
        return 0

# 获取已采样数据，vars 表示变量集
def getSampledData(vars):
    #use getVal to populate a dict
    #return a dict {path:value}
    # 样本
    samples = {}
    # 对象或文件的访问路径
    for path in vars["paths"]:
        # 键列表
        keys = path.split('.')
        samples[path] = getVal(globals()['odrives'], keys)

    return samples

# 调用函数，odrives 表示可访问的ODrive设备集合，keyList 表示用于逐层访问对象的键序列
def callFunc(odrives, keyList):
    try:
        #index = int(''.join([char for char in keyList.pop(0) if char.isnumeric()]))
        # ODrive设备对象
        odrv = keyList.pop(0)
        # 只读
        RO = odrives[odrv]
        # 键
        for key in keyList:
            RO = getattr(RO, key)
        if hasattr(RO, '__call__'):
            RO.__call__()
    except fibre.ObjectLostError:
        handle_disconnect(odrv)
    except:
        print("fcn call failed")

if __name__ == "__main__":
    print("args from python: " + str(sys.argv[1:0]))
    #print(sys.argv[1:])
    # try to import based on command line arguments or config file

    # 选项路径
    for optPath in sys.argv[1:]:
        print("adding " + str(optPath.rstrip()) + " to import path for odrive_server.py")
        sys.path.insert(0,optPath.rstrip())

    import odrive
    import odrive.utils # for dump_errors()
    import fibre

    # global for holding references to all connected odrives
    globals()['odrives'] = {}
    # global dict {'odriveX': True/False} where True/False reflects status of connection
    # on handle_disconnect, set it to False. On connection, set it to True
    globals()['odrives_status'] = {}
    globals()['discovered_devices'] = []
    # spinlock
    globals()['inUse'] = False

    log = fibre.Logger(verbose=False)
    # 关闭
    shutdown = fibre.Event()

    socketio.run(app, host='0.0.0.0', port=5000)
