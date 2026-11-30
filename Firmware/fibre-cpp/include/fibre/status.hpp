#ifndef __FIBRE_STATUS_HPP
#define __FIBRE_STATUS_HPP

namespace fibre {

enum Status {
    kFibreOk, // kFibre成功
    // kFibre忙
    kFibreBusy, //<! The request will complete asynchronously
    // kFibre已取消
    kFibreCancelled, //!< The operation was cancelled due to a request by the application or the remote peer
    // kFibre已关闭
    kFibreClosed, //!< The operation has finished orderly or shall be finished orderly
    // kFibre无效参数
    kFibreInvalidArgument, //!< Bug in the application
    // kFibre内部错误
    kFibreInternalError, //!< Bug in the local fibre implementation
    // kFibre协议错误
    kFibreProtocolError, //!< A remote peer is misbehaving (indicates bug in the remote peer)
    // kFibre主机不可达
    kFibreHostUnreachable, //!< The remote peer can no longer be reached
    //kFibreInsufficientData, // maybe we will introduce this to tell the caller that the granularity of the data is too small
};

}

#endif // __FIBRE_STATUS_HPP