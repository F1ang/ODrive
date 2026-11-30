class DfuStatus:
    # 成功
    OK                 = 0x00
    # 错误目标
    ERROR_TARGET       = 0x01
    # 错误文件
    ERROR_FILE         = 0x02
    # 错误写入
    ERROR_WRITE        = 0x03
    # 错误擦除
    ERROR_ERASE        = 0x04
    # 错误检查已擦除
    ERROR_CHECK_ERASED = 0x05
    # 错误进度
    ERROR_PROG         = 0x06
    # 错误校验
    ERROR_VERIFY       = 0x07
    # 错误地址
    ERROR_ADDRESS      = 0x08
    # 错误尚未完成
    ERROR_NOTDONE      = 0x09
    # 错误固件
    ERROR_FIRMWARE     = 0x0a
    # 错误厂商
    ERROR_VENDOR       = 0x0b
    # 错误USBR
    ERROR_USBR         = 0x0c
    # 错误POR
    ERROR_POR          = 0x0d
    # 错误未知
    ERROR_UNKNOWN      = 0x0e
    # 错误STALLEDPKT
    ERROR_STALLEDPKT   = 0x0f

