from cantools.database import *
from odrive.enums import *

# 报文列表
msgList = []
# 节点
nodes = [can.Node('Master')]
# 总线
buses = [can.Bus('ODrive', None, 100000)]

# 轴标识符
for axisID in range(0, 8):
    # 新节点
    newNode = can.Node(f"ODrive_Axis{axisID}")
    nodes.append(newNode)

    # 0x00 - NMT Message (Reserved)

    # 0x001 - Heartbeat
    # axisError 表示轴错误，error 表示错误
    axisError = can.Signal("Axis_Error", 0, 32, receivers=['Master'], choices={error.value: error.name for error in AxisError})
    # axisState 表示轴状态，state 表示状态
    axisState = can.Signal("Axis_State", 32, 8, receivers=['Master'], choices={state.value: state.name for state in AxisState})
    # 电机错误标志
    motorErrorFlag = can.Signal("Motor_Error_Flag", 40, 1, receivers=['Master'])
    # 编码器错误标志
    encoderErrorFlag = can.Signal("Encoder_Error_Flag", 48, 1, receivers=['Master'])
    # 控制器错误标志
    controllerErrorFlag = can.Signal("Controller_Error_Flag", 56, 1, receivers=['Master'])
    # 轨迹完成标志
    trajectoryDoneFlag = can.Signal("Trajectory_Done_Flag", 63, 1, receivers=['Master'])

    # 心跳报文
    heartbeatMsg = can.Message(
        0x001, "Heartbeat", 8, 
        [
            axisError, 
            axisState, 
            motorErrorFlag, 
            encoderErrorFlag, 
            controllerErrorFlag,
            trajectoryDoneFlag
        ], send_type='cyclic', cycle_time=100, senders=[newNode.name]
    )

    # 0x002 - E-Stop Message
    # 急停报文
    estopMsg = can.Message(0x002, "Estop", 0, [], senders=['Master'])

    # 0x003 - Motor Error
    # 电机错误
    motorError = can.Signal("Motor_Error", 0, 32, receivers=['Master'], choices={error.value: error.name for error in MotorError})
    # 电机错误报文
    motorErrorMsg = can.Message(0x003, "Get_Motor_Error", 8, [motorError], senders=[newNode.name])

    # 0x004 - Encoder Error
    # 编码器错误
    encoderError = can.Signal("Encoder_Error", 0, 32, receivers=['Master'], choices={error.value: error.name for error in EncoderError})
    # 编码器错误报文
    encoderErrorMsg = can.Message(
        0x004, "Get_Encoder_Error", 8, [encoderError], senders=[newNode.name]
    )

    # 0x005 - Sensorless Error
    # 无传感器错误
    sensorlessError = can.Signal("Sensorless_Error", 0, 32, receivers=['Master'], choices={error.value: error.name for error in SensorlessEstimatorError})
    # 无传感器错误报文
    sensorlessErrorMsg = can.Message(
        0x005, "Get_Sensorless_Error", 8, [sensorlessError], senders=[newNode.name]
    )

    # 0x006 - Axis Node ID
    # 轴节点标识符
    axisNodeID = can.Signal("Axis_Node_ID", 0, 32, receivers=[newNode.name])
    # 轴节点报文
    axisNodeMsg = can.Message(0x006, "Set_Axis_Node_ID", 8, [axisNodeID], senders=['Master'])

    # 0x007 - Requested State
    # 轴请求的状态
    axisRequestedState = can.Signal("Axis_Requested_State", 0, 32, receivers=[newNode.name], choices={state.value: state.name for state in AxisState})
    # 设置轴状态
    setAxisState = can.Message(
        0x007, "Set_Axis_State", 8, [axisRequestedState], senders=['Master']
    )

    # 0x008 - Startup Config (Reserved)

    # 0x009 - Encoder Estimates
    # 编码器位置估计值
    encoderPosEstimate = can.Signal("Pos_Estimate", 0, 32, is_float=True, receivers=['Master'], unit='rev')
    # 编码器速度估计值
    encoderVelEstimate = can.Signal("Vel_Estimate", 32, 32, is_float=True, receivers=['Master'], unit='rev/s')
    # 编码器估计值
    encoderEstimates = can.Message(
        0x009, "Get_Encoder_Estimates", 8, [encoderPosEstimate, encoderVelEstimate], senders=[newNode.name], send_type='cyclic', cycle_time=10
    )

    # 0x00A - Get Encoder Count
    # 编码器累计计数
    encoderShadowCount = can.Signal("Shadow_Count", 0, 32, receivers=['Master'], unit='counts')
    # 编码器计数In每转计数
    encoderCountInCPR = can.Signal("Count_in_CPR", 32, 32, receivers=['Master'], unit='counts')
    # 编码器计数报文
    encoderCountMsg = can.Message(
        0x00A, "Get_Encoder_Count", 8, [encoderShadowCount, encoderCountInCPR], senders=[newNode.name]
    )

    # 0x00B - Set Controller Modes
    # 控制模式
    controlMode = can.Signal("Control_Mode", 0, 32, receivers=[newNode.name], choices={state.value: state.name for state in ControlMode})
    # 输入模式
    inputMode = can.Signal("Input_Mode", 32, 32, receivers=[newNode.name], choices={state.value: state.name for state in InputMode})
    # 设置控制器模式报文
    setControllerModeMsg = can.Message(
        0x00B, "Set_Controller_Mode", 8, [controlMode, inputMode], senders=['Master']
    )

    # 0x00C - Set Input Pos
    # 输入位置
    inputPos = can.Signal("Input_Pos", 0, 32, is_float=True, receivers=[newNode.name], unit='rev')
    # 速度前馈
    velFF = can.Signal("Vel_FF", 32, 16, is_signed=True, scale=0.001, receivers=[newNode.name], unit='rev/s')
    # 转矩前馈
    torqueFF = can.Signal("Torque_FF", 48, 16, is_signed=True, scale=0.001, receivers=[newNode.name], unit='Nm')
    # 设置输入位置报文
    setInputPosMsg = can.Message(
        0x00C, "Set_Input_Pos", 8, [inputPos, velFF, torqueFF], senders=['Master']
    )

    # 0x00D - Set Input Vel
    # 输入速度
    inputVel = can.Signal("Input_Vel", 0, 32, is_float=True, receivers=[newNode.name], unit='rev')
    # 输入转矩前馈
    inputTorqueFF = can.Signal("Input_Torque_FF", 32, 32, is_float=True, receivers=[newNode.name], unit='rev/s')
    # 设置输入速度报文
    setInputVelMsg = can.Message(
        0x00D, "Set_Input_Vel", 8, [inputVel, inputTorqueFF], senders=['Master']
    )

    # 0x00E - Set Input Torque
    # 输入转矩
    inputTorque = can.Signal("Input_Torque", 0, 32, is_float=True, receivers=[newNode.name], unit='Nm')
    # 设置输入Tq报文
    setInputTqMsg = can.Message(
        0x00E, "Set_Input_Torque", 8, [inputTorque], senders=['Master']
    )

    # 0x00F - Set Velocity Limit
    # 速度限值
    velLimit = can.Signal("Velocity_Limit", 0, 32, is_float=True, receivers=[newNode.name], unit='rev/s')
    # 电流限值
    currentLimit = can.Signal("Current_Limit", 32, 32, is_float=True, receivers=[newNode.name], unit='A')
    # 设置速度限值报文
    setVelLimMsg = can.Message(
        0x00F, "Set_Limits", 8, [velLimit, currentLimit], senders=['Master']
    )

    # 0x010 - Start Anticogging
    # 启动齿槽转矩补偿报文
    startAnticoggingMsg = can.Message(0x010, "Start_Anticogging", 0, [], senders=['Master'])

    # 0x011 - Set Traj Vel Limit
    # 轨迹速度限值
    trajVelLim = can.Signal("Traj_Vel_Limit", 0, 32, is_float=True, receivers=[newNode.name], unit='rev/s')
    # 设置轨迹速度报文
    setTrajVelMsg = can.Message(
        0x011, "Set_Traj_Vel_Limit", 8, [trajVelLim], senders=['Master']
    )

    # 0x012 - Set Traj Accel Limits
    # 轨迹加速度限值
    trajAccelLim = can.Signal("Traj_Accel_Limit", 0, 32, is_float=True, receivers=[newNode.name], unit='rev/s^2')
    # 轨迹减速度限值
    trajDecelLim = can.Signal("Traj_Decel_Limit", 32, 32, is_float=True, receivers=[newNode.name], unit='rev/s^2')
    # 设置轨迹加速度报文
    setTrajAccelMsg = can.Message(
        0x012, "Set_Traj_Accel_Limits", 8, [trajAccelLim, trajDecelLim], senders=['Master']
    )

    # 0x013 - Set Traj Inertia
    # 轨迹转动惯量
    trajInertia = can.Signal("Traj_Inertia", 0, 32, is_float=True, receivers=[newNode.name], unit='Nm / (rev/s^2)')
    # 轨迹转动惯量报文
    trajInertiaMsg = can.Message(
        0x013, "Set_Traj_Inertia", 8, [trajInertia], senders=['Master']
    )

    # 0x014 - Get Iq
    # q轴电流设定值
    iqSetpoint = can.Signal("Iq_Setpoint", 0, 32, is_float=True, receivers=['Master'], unit='A')
    # q轴电流实测值
    iqMeasured = can.Signal("Iq_Measured", 32, 32, is_float=True, receivers=['Master'], unit='A')
    # 获取q轴电流报文
    getIqMsg = can.Message(0x014, "Get_Iq", 8, [iqSetpoint, iqMeasured], senders=[newNode.name])

    # 0x015 - Get Sensorless Estimates
    # 无传感器位置估计值
    sensorlessPosEstimate = can.Signal("Sensorless_Pos_Estimate", 0, 32, is_float=True, receivers=['Master'], unit='rev')
    # 无传感器速度估计值
    sensorlessVelEstimate = can.Signal("Sensorless_Vel_Estimate", 32, 32, is_float=True, receivers=['Master'], unit='rev/s')
    # 获取无传感器Est报文
    getSensorlessEstMsg = can.Message(0x015, "Get_Sensorless_Estimates", 8, [sensorlessPosEstimate, sensorlessVelEstimate], senders=[newNode.name])

    # 0x016 - Reboot ODrive
    # 重启报文
    rebootMsg = can.Message(0x016, "Reboot", 0, [], senders=['Master'])

    # 0x017 - Get vbus Voltage and Current
    # 总线电压
    busVoltage = can.Signal("Bus_Voltage", 0, 32, is_float=True, receivers=['Master'], unit='V')
    # 总线电流
    busCurrent = can.Signal("Bus_Current", 32, 32, is_float=True, receivers=['Master'], unit='A')
    # 获取母线VC报文
    getVbusVCMsg = can.Message(0x017, "Get_Bus_Voltage_Current", 8, [busVoltage, busCurrent], senders=[newNode.name])

    # 0x018 - Clear Errors
    # 清除错误报文
    clearErrorsMsg = can.Message(0x018, "Clear_Errors", 0, [], senders=['Master'])

    # 0x019 - Set Linear Count
    # 位置
    position = can.Signal("Position", 0, 32, is_signed=True, receivers=[newNode.name], unit='counts')
    # 设置线性计数报文
    setLinearCountMsg = can.Message(0x019, "Set_Linear_Count", 8, [position], senders=['Master'])

    # 0x01A - Set Pos gain
    # 位置增益
    posGain = can.Signal("Pos_Gain", 0, 32, is_float=True, receivers=[newNode.name], unit='(rev/s) / rev')
    # 设置位置增益报文
    setPosGainMsg = can.Message(0x01A, "Set_Pos_Gain", 8, [posGain], senders=['Master'])

    # 0x01B - Set Vel Gains
    # 速度增益
    velGain = can.Signal("Vel_Gain", 0, 32, is_float=True, receivers=[newNode.name], unit='Nm / (rev/s)')
    # 速度Int增益
    velIntGain = can.Signal("Vel_Integrator_Gain", 32, 32, is_float=True, receivers=[newNode.name], unit='(Nm / (rev/s)) / s')
    # 设置速度增益报文
    setVelGainsMsg = can.Message(0x01B, "Set_Vel_Gains", 8, [velGain, velIntGain], senders=['Master'])

    # 0x01C - Get ADC Voltage
    # ADC电压
    adcVoltage = can.Signal("ADC_Voltage", 0, 32, is_float=True, receivers=['Master'], unit='V')
    # 获取ADC电压报文
    getADCVoltageMsg = can.Message(0x01C, "Get_ADC_Voltage", 8, [adcVoltage], senders=[newNode.name])

    # 0x01D - Controller Error
    # 控制器错误
    controllerError = can.Signal("Controller_Error", 0, 32, receivers=['Master'], choices={error.value: error.name for error in ControllerError})
    # 控制器错误报文
    controllerErrorMsg = can.Message(
        0x01D, "Get_Controller_Error", 8, [controllerError], senders=[newNode.name]
    )

    # 轴报文
    axisMsgs = [
        heartbeatMsg,
        motorErrorMsg,
        encoderErrorMsg,
        sensorlessErrorMsg,
        axisNodeMsg,
        setAxisState,
        encoderEstimates,
        encoderCountMsg,
        setControllerModeMsg,
        setInputPosMsg,
        setInputVelMsg,
        setInputTqMsg,
        setVelLimMsg,
        startAnticoggingMsg,
        setTrajVelMsg,
        setTrajAccelMsg,
        trajInertiaMsg,
        getIqMsg,
        getSensorlessEstMsg,
        rebootMsg,
        getVbusVCMsg,
        clearErrorsMsg,
        setLinearCountMsg,
        setPosGainMsg,
        setVelGainsMsg,
        getADCVoltageMsg,
        controllerErrorMsg,
    ]

    # 主控报文
    masterMsgs = [
        estopMsg,
    ]

    # Prepend Axis ID to each message name
    # 报文
    for msg in axisMsgs:
        msg.name = f"Axis{axisID}_{msg.name}"
        msg.frame_id |= (axisID << 5)
        # for signal in msg.signals:
        #     signal.name = f"{signal.name}_Axis{axisID}"
        #     signal.name = f"Axis{axisID}_{signal.name}"

    msgList.append(axisMsgs)
    

from itertools import chain
msgList = list(chain.from_iterable(msgList))

# 数据库
db = can.Database(msgList, nodes, buses, version='0.5.6')

dump_file(db, "odrive-cansimple.dbc")
db = load_file("odrive-cansimple.dbc")
# print(db)
