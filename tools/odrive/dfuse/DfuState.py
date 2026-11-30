class DfuState():
    # 应用空闲
    APP_IDLE                = 0x00
    # 应用分离
    APP_DETACH              = 0x01
    # DFU空闲
    DFU_IDLE                = 0x02
    # DFU下载同步
    DFU_DOWNLOAD_SYNC       = 0x03
    # DFU下载忙
    DFU_DOWNLOAD_BUSY       = 0x04
    # DFU下载空闲
    DFU_DOWNLOAD_IDLE       = 0x05
    # DFU清单同步
    DFU_MANIFEST_SYNC       = 0x06
    # DFU清单
    DFU_MANIFEST            = 0x07
    # DFU清单等待复位
    DFU_MANIFEST_WAIT_RESET = 0x08
    # DFU上传空闲
    DFU_UPLOAD_IDLE         = 0x09
    # DFU错误
    DFU_ERROR               = 0x0a

