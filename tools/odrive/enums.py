
# TODO: This file is dangerous because the enums could potentially change between API versions. Should transmit as part of the JSON.
# To regenerate this file, nagivate to the top level of the ODrive repository and run:
#   python Firmware/interface_generator_stub.py --definitions Firmware/odrive-interface.yaml --template tools/enums_template.j2 --output tools/odrive/enums.py

import enum

# ODrive.GpioMode
# GPIO模式（数字量）
GPIO_MODE_DIGITAL                        = 0
# GPIO模式（数字量上下拉上升）
GPIO_MODE_DIGITAL_PULL_UP                = 1
# GPIO模式（数字量上下拉下降）
GPIO_MODE_DIGITAL_PULL_DOWN              = 2
# GPIO模式（模拟量IN）
GPIO_MODE_ANALOG_IN                      = 3
# GPIO模式（使用逻辑串口A）
GPIO_MODE_UART_A                         = 4
# GPIO模式（使用逻辑串口B）
GPIO_MODE_UART_B                         = 5
# GPIO模式（使用逻辑串口C）
GPIO_MODE_UART_C                         = 6
# GPIO模式（使用CAN接口A）
GPIO_MODE_CAN_A                          = 7
# GPIO模式（使用I²C接口A）
GPIO_MODE_I2C_A                          = 8
# GPIO模式（使用SPI接口A）
GPIO_MODE_SPI_A                          = 9
# GPIO模式（使用脉宽调制输入）
GPIO_MODE_PWM                            = 10
# GPIO模式（编码器0）
GPIO_MODE_ENC0                           = 11
# GPIO模式（编码器1）
GPIO_MODE_ENC1                           = 12
# GPIO模式（编码器2）
GPIO_MODE_ENC2                           = 13
# GPIO模式（机械制动）
GPIO_MODE_MECH_BRAKE                     = 14
# GPIO模式（状态）
GPIO_MODE_STATUS                         = 15

# ODrive.StreamProtocolType
# 数据流协议（使用Fibre对象协议）
STREAM_PROTOCOL_TYPE_FIBRE               = 0
# 数据流协议（使用ASCII命令协议）
STREAM_PROTOCOL_TYPE_ASCII               = 1
# 数据流协议（标准输出）
STREAM_PROTOCOL_TYPE_STDOUT              = 2
# 数据流协议（ASCII与标准输出）
STREAM_PROTOCOL_TYPE_ASCII_AND_STDOUT    = 3

# ODrive.Can.Protocol
# 协议简单
PROTOCOL_SIMPLE                          = 0x00000001

# ODrive.Axis.AxisState
# 轴状态（未定义）
AXIS_STATE_UNDEFINED                     = 0
# 轴状态（空闲）
AXIS_STATE_IDLE                          = 1
# 轴状态（启动序列）
AXIS_STATE_STARTUP_SEQUENCE              = 2
# 轴状态（全部校准序列）
AXIS_STATE_FULL_CALIBRATION_SEQUENCE     = 3
# 轴状态（电机校准）
AXIS_STATE_MOTOR_CALIBRATION             = 4
# 轴状态（编码器索引搜索）
AXIS_STATE_ENCODER_INDEX_SEARCH          = 6
# 轴状态（编码器偏移校准）
AXIS_STATE_ENCODER_OFFSET_CALIBRATION    = 7
# 轴状态（已关闭循环控制）
AXIS_STATE_CLOSED_LOOP_CONTROL           = 8
# 轴状态（开环锁定旋转）
AXIS_STATE_LOCKIN_SPIN                   = 9
# 轴状态（编码器方向查找）
AXIS_STATE_ENCODER_DIR_FIND              = 10
# 轴状态（回零）
AXIS_STATE_HOMING                        = 11
# 轴状态（编码器霍尔极性校准）
AXIS_STATE_ENCODER_HALL_POLARITY_CALIBRATION = 12
# 轴状态（编码器霍尔相位校准）
AXIS_STATE_ENCODER_HALL_PHASE_CALIBRATION = 13

# ODrive.Encoder.Mode
# 编码器模式（增量）
ENCODER_MODE_INCREMENTAL                 = 0
# 编码器模式（霍尔）
ENCODER_MODE_HALL                        = 1
# 编码器模式（正余弦）
ENCODER_MODE_SINCOS                      = 2
# 编码器模式（SPI绝对值CUI）
ENCODER_MODE_SPI_ABS_CUI                 = 256
# 编码器模式（SPI绝对值AMS）
ENCODER_MODE_SPI_ABS_AMS                 = 257
# 编码器模式（SPI绝对值AEAT）
ENCODER_MODE_SPI_ABS_AEAT                = 258
# 编码器模式（SPI绝对值RLS）
ENCODER_MODE_SPI_ABS_RLS                 = 259
# 编码器模式（SPI绝对值MA732）
ENCODER_MODE_SPI_ABS_MA732               = 260

# ODrive.Controller.ControlMode
# 控制模式（电压控制）
CONTROL_MODE_VOLTAGE_CONTROL             = 0
# 控制模式（转矩控制）
CONTROL_MODE_TORQUE_CONTROL              = 1
# 控制模式（速度控制）
CONTROL_MODE_VELOCITY_CONTROL            = 2
# 控制模式（位置控制）
CONTROL_MODE_POSITION_CONTROL            = 3

# ODrive.Controller.InputMode
# 输入模式（未启用）
INPUT_MODE_INACTIVE                      = 0
# 输入模式（直通）
INPUT_MODE_PASSTHROUGH                   = 1
# 输入模式（速度斜坡）
INPUT_MODE_VEL_RAMP                      = 2
# 输入模式（位置滤波）
INPUT_MODE_POS_FILTER                    = 3
# 输入模式（混合通道）
INPUT_MODE_MIX_CHANNELS                  = 4
# 输入模式（梯形轨迹轨迹）
INPUT_MODE_TRAP_TRAJ                     = 5
# 输入模式（转矩斜坡）
INPUT_MODE_TORQUE_RAMP                   = 6
# 输入模式（镜像）
INPUT_MODE_MIRROR                        = 7
# 输入模式（调谐）
INPUT_MODE_TUNING                        = 8

# ODrive.Motor.MotorType
# 电机类型（高电流）
MOTOR_TYPE_HIGH_CURRENT                  = 0
# 电机类型（云台）
MOTOR_TYPE_GIMBAL                        = 2
# 电机类型（感应电机）
MOTOR_TYPE_ACIM                          = 3

# ODrive.Error
# 设备故障（无）
ODRIVE_ERROR_NONE                        = 0x00000000
# 设备故障（漏掉了一次控制循环）
ODRIVE_ERROR_CONTROL_ITERATION_MISSED    = 0x00000001
# 设备故障（直流母线欠压）
ODRIVE_ERROR_DC_BUS_UNDER_VOLTAGE        = 0x00000002
# 设备故障（直流母线过压）
ODRIVE_ERROR_DC_BUS_OVER_VOLTAGE         = 0x00000004
# 设备故障（回馈电流超过允许的上限）
ODRIVE_ERROR_DC_BUS_OVER_REGEN_CURRENT   = 0x00000008
# 设备故障（直流母线电流超过正向上限）
ODRIVE_ERROR_DC_BUS_OVER_CURRENT         = 0x00000010
# 设备故障（制动输出的开关死区时间不足）
ODRIVE_ERROR_BRAKE_DEADTIME_VIOLATION    = 0x00000020
# 设备故障（制动输出的占空比为非数值）
ODRIVE_ERROR_BRAKE_DUTY_CYCLE_NAN        = 0x00000040
# 设备故障（制动电阻配置值无效）
ODRIVE_ERROR_INVALID_BRAKE_RESISTANCE    = 0x00000080

# ODrive.Can.Error
# CAN错误无
CAN_ERROR_NONE                           = 0x00000000
# CAN错误重复CAN标识符
CAN_ERROR_DUPLICATE_CAN_IDS              = 0x00000001

# ODrive.Axis.Error
# 轴故障（无）
AXIS_ERROR_NONE                          = 0x00000000
# 轴故障（无效状态）
AXIS_ERROR_INVALID_STATE                 = 0x00000001
# 轴故障（电机失败）
AXIS_ERROR_MOTOR_FAILED                  = 0x00000040
# 轴故障（无传感器估算器失败）
AXIS_ERROR_SENSORLESS_ESTIMATOR_FAILED   = 0x00000080
# 轴故障（编码器失败）
AXIS_ERROR_ENCODER_FAILED                = 0x00000100
# 轴故障（控制器失败）
AXIS_ERROR_CONTROLLER_FAILED             = 0x00000200
# 轴故障（看门狗定时器已过期）
AXIS_ERROR_WATCHDOG_TIMER_EXPIRED        = 0x00000800
# 轴故障（最小限位开关已触发）
AXIS_ERROR_MIN_ENDSTOP_PRESSED           = 0x00001000
# 轴故障（最大限位开关已触发）
AXIS_ERROR_MAX_ENDSTOP_PRESSED           = 0x00002000
# 轴故障（急停请求的）
AXIS_ERROR_ESTOP_REQUESTED               = 0x00004000
# 轴故障（回零缺少限位开关）
AXIS_ERROR_HOMING_WITHOUT_ENDSTOP        = 0x00020000
# 轴故障（过载温度）
AXIS_ERROR_OVER_TEMP                     = 0x00040000
# 轴故障（未知位置）
AXIS_ERROR_UNKNOWN_POSITION              = 0x00080000

# ODrive.Motor.Error
# 电机故障（无）
MOTOR_ERROR_NONE                         = 0x00000000
# 电机故障（相位电阻输出的范围）
MOTOR_ERROR_PHASE_RESISTANCE_OUT_OF_RANGE = 0x00000001
# 电机故障（相位电感输出的范围）
MOTOR_ERROR_PHASE_INDUCTANCE_OUT_OF_RANGE = 0x00000002
# 电机故障（驱动故障）
MOTOR_ERROR_DRV_FAULT                    = 0x00000008
# 电机故障（控制截止时间遗漏）
MOTOR_ERROR_CONTROL_DEADLINE_MISSED      = 0x00000010
# 电机故障（调制幅值）
MOTOR_ERROR_MODULATION_MAGNITUDE         = 0x00000080
# 电机故障（电流检测饱和）
MOTOR_ERROR_CURRENT_SENSE_SATURATION     = 0x00000400
# 电机故障（电流限值违规）
MOTOR_ERROR_CURRENT_LIMIT_VIOLATION      = 0x00001000
# 电机故障（调制是否非数）
MOTOR_ERROR_MODULATION_IS_NAN            = 0x00010000
# 电机故障（电机热敏电阻过载温度）
MOTOR_ERROR_MOTOR_THERMISTOR_OVER_TEMP   = 0x00020000
# 电机故障（MOS管热敏电阻过载温度）
MOTOR_ERROR_FET_THERMISTOR_OVER_TEMP     = 0x00040000
# 电机故障（定时器更新遗漏）
MOTOR_ERROR_TIMER_UPDATE_MISSED          = 0x00080000
# 电机故障（电流测量值不可用）
MOTOR_ERROR_CURRENT_MEASUREMENT_UNAVAILABLE = 0x00100000
# 电机故障（控制器失败）
MOTOR_ERROR_CONTROLLER_FAILED            = 0x00200000
# 电机故障（I总线输出的范围）
MOTOR_ERROR_I_BUS_OUT_OF_RANGE           = 0x00400000
# 电机故障（制动电阻器已关闭输出）
MOTOR_ERROR_BRAKE_RESISTOR_DISARMED      = 0x00800000
# 电机故障（系统电平）
MOTOR_ERROR_SYSTEM_LEVEL                 = 0x01000000
# 电机故障（异常时序）
MOTOR_ERROR_BAD_TIMING                   = 0x02000000
# 电机故障（未知相位估计值）
MOTOR_ERROR_UNKNOWN_PHASE_ESTIMATE       = 0x04000000
# 电机故障（未知相位速度）
MOTOR_ERROR_UNKNOWN_PHASE_VEL            = 0x08000000
# 电机故障（未知转矩）
MOTOR_ERROR_UNKNOWN_TORQUE               = 0x10000000
# 电机故障（未知电流命令）
MOTOR_ERROR_UNKNOWN_CURRENT_COMMAND      = 0x20000000
# 电机故障（未知电流测量值）
MOTOR_ERROR_UNKNOWN_CURRENT_MEASUREMENT  = 0x40000000
# 电机故障（未知母线电压）
MOTOR_ERROR_UNKNOWN_VBUS_VOLTAGE         = 0x80000000
# 电机故障（未知电压命令）
MOTOR_ERROR_UNKNOWN_VOLTAGE_COMMAND      = 0x100000000
# 电机故障（未知增益）
MOTOR_ERROR_UNKNOWN_GAINS                = 0x200000000
# 电机故障（控制器初始化中）
MOTOR_ERROR_CONTROLLER_INITIALIZING      = 0x400000000
# 电机故障（不平衡各相）
MOTOR_ERROR_UNBALANCED_PHASES            = 0x800000000

# ODrive.Controller.Error
# 控制器故障（无）
CONTROLLER_ERROR_NONE                    = 0x00000000
# 控制器故障（超速）
CONTROLLER_ERROR_OVERSPEED               = 0x00000001
# 控制器故障（无效输入模式）
CONTROLLER_ERROR_INVALID_INPUT_MODE      = 0x00000002
# 控制器故障（不稳定增益）
CONTROLLER_ERROR_UNSTABLE_GAIN           = 0x00000004
# 控制器故障（无效镜像轴）
CONTROLLER_ERROR_INVALID_MIRROR_AXIS     = 0x00000008
# 控制器故障（无效加载编码器）
CONTROLLER_ERROR_INVALID_LOAD_ENCODER    = 0x00000010
# 控制器故障（无效估计值）
CONTROLLER_ERROR_INVALID_ESTIMATE        = 0x00000020
# 控制器故障（无效周期性范围）
CONTROLLER_ERROR_INVALID_CIRCULAR_RANGE  = 0x00000040
# 控制器故障（失步已检测到）
CONTROLLER_ERROR_SPINOUT_DETECTED        = 0x00000080

# ODrive.Encoder.Error
# 编码器故障（无）
ENCODER_ERROR_NONE                       = 0x00000000
# 编码器故障（不稳定增益）
ENCODER_ERROR_UNSTABLE_GAIN              = 0x00000001
# 编码器故障（每转计数极对数不匹配）
ENCODER_ERROR_CPR_POLEPAIRS_MISMATCH     = 0x00000002
# 编码器故障（无响应）
ENCODER_ERROR_NO_RESPONSE                = 0x00000004
# 编码器故障（不支持编码器模式）
ENCODER_ERROR_UNSUPPORTED_ENCODER_MODE   = 0x00000008
# 编码器故障（非法霍尔状态）
ENCODER_ERROR_ILLEGAL_HALL_STATE         = 0x00000010
# 编码器故障（索引未已发现尚未）
ENCODER_ERROR_INDEX_NOT_FOUND_YET        = 0x00000020
# 编码器故障（绝对值SPI超时）
ENCODER_ERROR_ABS_SPI_TIMEOUT            = 0x00000040
# 编码器故障（绝对值SPI通信失败）
ENCODER_ERROR_ABS_SPI_COM_FAIL           = 0x00000080
# 编码器故障（绝对值SPI未就绪）
ENCODER_ERROR_ABS_SPI_NOT_READY          = 0x00000100
# 编码器故障（霍尔未已校准尚未）
ENCODER_ERROR_HALL_NOT_CALIBRATED_YET    = 0x00000200

# ODrive.SensorlessEstimator.Error
# 无传感器估算器故障（无）
SENSORLESS_ESTIMATOR_ERROR_NONE          = 0x00000000
# 无传感器估算器故障（不稳定增益）
SENSORLESS_ESTIMATOR_ERROR_UNSTABLE_GAIN = 0x00000001
# 无传感器估算器故障（未知电流测量值）
SENSORLESS_ESTIMATOR_ERROR_UNKNOWN_CURRENT_MEASUREMENT = 0x00000002
class GpioMode(enum.Enum):
    # 数字量
    DIGITAL                                  = 0
    # 数字量上下拉上升
    DIGITAL_PULL_UP                          = 1
    # 数字量上下拉下降
    DIGITAL_PULL_DOWN                        = 2
    # 模拟量IN
    ANALOG_IN                                = 3
    # 使用逻辑串口A
    UART_A                                   = 4
    # 使用逻辑串口B
    UART_B                                   = 5
    # 使用逻辑串口C
    UART_C                                   = 6
    # 使用CAN接口A
    CAN_A                                    = 7
    # 使用I²C接口A
    I2C_A                                    = 8
    # 使用SPI接口A
    SPI_A                                    = 9
    # 使用脉宽调制输入
    PWM                                      = 10
    # 编码器0
    ENC0                                     = 11
    # 编码器1
    ENC1                                     = 12
    # 编码器2
    ENC2                                     = 13
    # 机械制动
    MECH_BRAKE                               = 14
    # 状态
    STATUS                                   = 15
class StreamProtocolType(enum.Enum):
    # 使用Fibre对象协议
    FIBRE                                    = 0
    # 使用ASCII命令协议
    ASCII                                    = 1
    # 标准输出
    STDOUT                                   = 2
    # ASCII与标准输出
    ASCII_AND_STDOUT                         = 3
class CanProtocol(enum.IntFlag):
    # 简单
    SIMPLE                                   = 0x00000001
class AxisState(enum.Enum):
    # 未定义
    UNDEFINED                                = 0
    # 空闲
    IDLE                                     = 1
    # 启动序列
    STARTUP_SEQUENCE                         = 2
    # 全部校准序列
    FULL_CALIBRATION_SEQUENCE                = 3
    # 电机校准
    MOTOR_CALIBRATION                        = 4
    # 编码器索引搜索
    ENCODER_INDEX_SEARCH                     = 6
    # 编码器偏移校准
    ENCODER_OFFSET_CALIBRATION               = 7
    # 已关闭循环控制
    CLOSED_LOOP_CONTROL                      = 8
    # 开环锁定旋转
    LOCKIN_SPIN                              = 9
    # 编码器方向查找
    ENCODER_DIR_FIND                         = 10
    # 回零
    HOMING                                   = 11
    # 编码器霍尔极性校准
    ENCODER_HALL_POLARITY_CALIBRATION        = 12
    # 编码器霍尔相位校准
    ENCODER_HALL_PHASE_CALIBRATION           = 13
class EncoderMode(enum.Enum):
    # 增量
    INCREMENTAL                              = 0
    # 霍尔
    HALL                                     = 1
    # 正余弦
    SINCOS                                   = 2
    # SPI绝对值CUI
    SPI_ABS_CUI                              = 256
    # SPI绝对值AMS
    SPI_ABS_AMS                              = 257
    # SPI绝对值AEAT
    SPI_ABS_AEAT                             = 258
    # SPI绝对值RLS
    SPI_ABS_RLS                              = 259
    # SPI绝对值MA732
    SPI_ABS_MA732                            = 260
class ControlMode(enum.Enum):
    # 电压控制
    VOLTAGE_CONTROL                          = 0
    # 转矩控制
    TORQUE_CONTROL                           = 1
    # 速度控制
    VELOCITY_CONTROL                         = 2
    # 位置控制
    POSITION_CONTROL                         = 3
class InputMode(enum.Enum):
    # 未启用
    INACTIVE                                 = 0
    # 直通
    PASSTHROUGH                              = 1
    # 速度斜坡
    VEL_RAMP                                 = 2
    # 位置滤波
    POS_FILTER                               = 3
    # 混合通道
    MIX_CHANNELS                             = 4
    # 梯形轨迹轨迹
    TRAP_TRAJ                                = 5
    # 转矩斜坡
    TORQUE_RAMP                              = 6
    # 镜像
    MIRROR                                   = 7
    # 调谐
    TUNING                                   = 8
class MotorType(enum.Enum):
    # 高电流
    HIGH_CURRENT                             = 0
    # 云台
    GIMBAL                                   = 2
    # 感应电机
    ACIM                                     = 3
class ODriveError(enum.IntFlag):
    # 无
    NONE                                     = 0x00000000
    # 漏掉了一次控制循环
    CONTROL_ITERATION_MISSED                 = 0x00000001
    # 直流母线欠压
    DC_BUS_UNDER_VOLTAGE                     = 0x00000002
    # 直流母线过压
    DC_BUS_OVER_VOLTAGE                      = 0x00000004
    # 回馈电流超过允许的上限
    DC_BUS_OVER_REGEN_CURRENT                = 0x00000008
    # 直流母线电流超过正向上限
    DC_BUS_OVER_CURRENT                      = 0x00000010
    # 制动输出的开关死区时间不足
    BRAKE_DEADTIME_VIOLATION                 = 0x00000020
    # 制动输出的占空比为非数值
    BRAKE_DUTY_CYCLE_NAN                     = 0x00000040
    # 制动电阻配置值无效
    INVALID_BRAKE_RESISTANCE                 = 0x00000080
class CanError(enum.IntFlag):
    # 无
    NONE                                     = 0x00000000
    # 重复CAN标识符
    DUPLICATE_CAN_IDS                        = 0x00000001
class AxisError(enum.IntFlag):
    # 无
    NONE                                     = 0x00000000
    # 无效状态
    INVALID_STATE                            = 0x00000001
    # 电机失败
    MOTOR_FAILED                             = 0x00000040
    # 无传感器估算器失败
    SENSORLESS_ESTIMATOR_FAILED              = 0x00000080
    # 编码器失败
    ENCODER_FAILED                           = 0x00000100
    # 控制器失败
    CONTROLLER_FAILED                        = 0x00000200
    # 看门狗定时器已过期
    WATCHDOG_TIMER_EXPIRED                   = 0x00000800
    # 最小限位开关已触发
    MIN_ENDSTOP_PRESSED                      = 0x00001000
    # 最大限位开关已触发
    MAX_ENDSTOP_PRESSED                      = 0x00002000
    # 急停请求的
    ESTOP_REQUESTED                          = 0x00004000
    # 回零缺少限位开关
    HOMING_WITHOUT_ENDSTOP                   = 0x00020000
    # 过载温度
    OVER_TEMP                                = 0x00040000
    # 未知位置
    UNKNOWN_POSITION                         = 0x00080000
class MotorError(enum.IntFlag):
    # 无
    NONE                                     = 0x00000000
    # 相位电阻输出的范围
    PHASE_RESISTANCE_OUT_OF_RANGE            = 0x00000001
    # 相位电感输出的范围
    PHASE_INDUCTANCE_OUT_OF_RANGE            = 0x00000002
    # 驱动故障
    DRV_FAULT                                = 0x00000008
    # 控制截止时间遗漏
    CONTROL_DEADLINE_MISSED                  = 0x00000010
    # 调制幅值
    MODULATION_MAGNITUDE                     = 0x00000080
    # 电流检测饱和
    CURRENT_SENSE_SATURATION                 = 0x00000400
    # 电流限值违规
    CURRENT_LIMIT_VIOLATION                  = 0x00001000
    # 调制是否非数
    MODULATION_IS_NAN                        = 0x00010000
    # 电机热敏电阻过载温度
    MOTOR_THERMISTOR_OVER_TEMP               = 0x00020000
    # MOS管热敏电阻过载温度
    FET_THERMISTOR_OVER_TEMP                 = 0x00040000
    # 定时器更新遗漏
    TIMER_UPDATE_MISSED                      = 0x00080000
    # 电流测量值不可用
    CURRENT_MEASUREMENT_UNAVAILABLE          = 0x00100000
    # 控制器失败
    CONTROLLER_FAILED                        = 0x00200000
    # I总线输出的范围
    I_BUS_OUT_OF_RANGE                       = 0x00400000
    # 制动电阻器已关闭输出
    BRAKE_RESISTOR_DISARMED                  = 0x00800000
    # 系统电平
    SYSTEM_LEVEL                             = 0x01000000
    # 异常时序
    BAD_TIMING                               = 0x02000000
    # 未知相位估计值
    UNKNOWN_PHASE_ESTIMATE                   = 0x04000000
    # 未知相位速度
    UNKNOWN_PHASE_VEL                        = 0x08000000
    # 未知转矩
    UNKNOWN_TORQUE                           = 0x10000000
    # 未知电流命令
    UNKNOWN_CURRENT_COMMAND                  = 0x20000000
    # 未知电流测量值
    UNKNOWN_CURRENT_MEASUREMENT              = 0x40000000
    # 未知母线电压
    UNKNOWN_VBUS_VOLTAGE                     = 0x80000000
    # 未知电压命令
    UNKNOWN_VOLTAGE_COMMAND                  = 0x100000000
    # 未知增益
    UNKNOWN_GAINS                            = 0x200000000
    # 控制器初始化中
    CONTROLLER_INITIALIZING                  = 0x400000000
    # 不平衡各相
    UNBALANCED_PHASES                        = 0x800000000
class ControllerError(enum.IntFlag):
    # 无
    NONE                                     = 0x00000000
    # 超速
    OVERSPEED                                = 0x00000001
    # 无效输入模式
    INVALID_INPUT_MODE                       = 0x00000002
    # 不稳定增益
    UNSTABLE_GAIN                            = 0x00000004
    # 无效镜像轴
    INVALID_MIRROR_AXIS                      = 0x00000008
    # 无效加载编码器
    INVALID_LOAD_ENCODER                     = 0x00000010
    # 无效估计值
    INVALID_ESTIMATE                         = 0x00000020
    # 无效周期性范围
    INVALID_CIRCULAR_RANGE                   = 0x00000040
    # 失步已检测到
    SPINOUT_DETECTED                         = 0x00000080
class EncoderError(enum.IntFlag):
    # 无
    NONE                                     = 0x00000000
    # 不稳定增益
    UNSTABLE_GAIN                            = 0x00000001
    # 每转计数极对数不匹配
    CPR_POLEPAIRS_MISMATCH                   = 0x00000002
    # 无响应
    NO_RESPONSE                              = 0x00000004
    # 不支持编码器模式
    UNSUPPORTED_ENCODER_MODE                 = 0x00000008
    # 非法霍尔状态
    ILLEGAL_HALL_STATE                       = 0x00000010
    # 索引未已发现尚未
    INDEX_NOT_FOUND_YET                      = 0x00000020
    # 绝对值SPI超时
    ABS_SPI_TIMEOUT                          = 0x00000040
    # 绝对值SPI通信失败
    ABS_SPI_COM_FAIL                         = 0x00000080
    # 绝对值SPI未就绪
    ABS_SPI_NOT_READY                        = 0x00000100
    # 霍尔未已校准尚未
    HALL_NOT_CALIBRATED_YET                  = 0x00000200
class SensorlessEstimatorError(enum.IntFlag):
    # 无
    NONE                                     = 0x00000000
    # 不稳定增益
    UNSTABLE_GAIN                            = 0x00000001
    # 未知电流测量值
    UNKNOWN_CURRENT_MEASUREMENT              = 0x00000002