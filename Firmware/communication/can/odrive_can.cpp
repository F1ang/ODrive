#include "odrive_can.hpp"

#include <can.h>
#include <cmsis_os.h>

#include "freertos_vars.h"
#include "utils.hpp"

// Safer context handling via maps instead of arrays
// #include <unordered_map>
// std::unordered_map<CAN_HandleTypeDef *, ODriveCAN *> ctxMap;


// 应用当前模块的配置
bool ODriveCAN::apply_config() {
    config_.parent = this;
    set_baud_rate(config_.baud_rate);
    return true;
}

// 重新初始化
bool ODriveCAN::reinit() {
    HAL_CAN_Stop(handle_);
    HAL_CAN_ResetError(handle_);
    return (HAL_CAN_Init(handle_) == HAL_OK)
        && (HAL_CAN_Start(handle_) == HAL_OK)
        && (HAL_CAN_ActivateNotification(handle_, CAN_IT_RX_FIFO0_MSG_PENDING | CAN_IT_RX_FIFO1_MSG_PENDING | CAN_IT_TX_MAILBOX_EMPTY) == HAL_OK);
}

// 启动服务端，handle 表示句柄
bool ODriveCAN::start_server(CAN_HandleTypeDef* handle) {
    handle_ = handle;

    handle_->Init.Prescaler = CAN_FREQ / config_.baud_rate;
    if (!reinit()) {
        return false;
    }

    // wrapper 表示包装器，ctx 表示调用方传递的上下文
    auto wrapper = [](void* ctx) {
        ((ODriveCAN*)ctx)->can_server_thread();
    };
    osThreadDef(can_server_thread_def, wrapper, osPriorityNormal, 0, stack_size_ / sizeof(StackType_t));
    thread_id_ = osThreadCreate(osThread(can_server_thread_def), this);

    return true;
}

// CAN服务端线程
void ODriveCAN::can_server_thread() {
    Protocol protocol = config_.protocol; // 协议

    if (protocol & PROTOCOL_SIMPLE) {
        can_simple_.init();
    }

    for (;;) {
        uint32_t status = HAL_CAN_GetError(handle_); // 状态
        if (status == HAL_CAN_ERROR_NONE) {
            uint32_t next_service_time = UINT32_MAX; // 下一项服务时间

            if (protocol & PROTOCOL_SIMPLE) {
                next_service_time = std::min(can_simple_.service_stack(), next_service_time);
            }

            process_rx_fifo(CAN_RX_FIFO0);
            process_rx_fifo(CAN_RX_FIFO1);
            HAL_CAN_ActivateNotification(handle_, CAN_IT_RX_FIFO0_MSG_PENDING | CAN_IT_RX_FIFO1_MSG_PENDING | CAN_IT_TX_MAILBOX_EMPTY);

            // wait at least 1ms to prevent busy-spin on failed sends
            osSemaphoreWait(sem_can, std::max(next_service_time, 1UL));
        } else if (status == HAL_CAN_ERROR_TIMEOUT) {
            HAL_CAN_ResetError(handle_);
            status = HAL_CAN_Start(handle_);
            if (status == HAL_OK)
                status = HAL_CAN_ActivateNotification(handle_, CAN_IT_RX_FIFO0_MSG_PENDING | CAN_IT_TX_MAILBOX_EMPTY);
        }
    }
}

// Set one of only a few common baud rates.  CAN doesn't do arbitrary baud rates well due to the time-quanta issue.
// 21 TQ allows for easy sampling at exactly 80% (recommended by Vector Informatik GmbH for high reliability systems)
// Conveniently, the CAN peripheral's 42MHz clock lets us easily create 21TQs for all common baud rates
// 设置总线波特率，baud_rate 表示总线波特率
bool ODriveCAN::set_baud_rate(uint32_t baud_rate) {
    uint32_t prescaler = CAN_FREQ / baud_rate; // 预分频器
    if (prescaler * baud_rate == CAN_FREQ) {
        // valid baud rate
        config_.baud_rate = baud_rate;
        if (handle_) {
            handle_->Init.Prescaler = prescaler;
            return reinit();
        }
        return true;
    } else {
        // invalid baud rate - ignore
        return false;
    }
}

// 处理接收FIFO，fifo 表示接收队列编号
void ODriveCAN::process_rx_fifo(uint32_t fifo) {
    while (HAL_CAN_GetRxFifoFillLevel(handle_, fifo)) {
        CAN_RxHeaderTypeDef header; // 头部
        can_Message_t rxmsg; // 接收报文
        HAL_CAN_GetRxMessage(handle_, fifo, &header, rxmsg.buf);

        rxmsg.isExt = header.IDE;
        rxmsg.id = rxmsg.isExt ? header.ExtId : header.StdId;  // If it's an extended message, pass the extended ID
        rxmsg.len = header.DLC;
        rxmsg.rtr = header.RTR;

        // TODO: this could be optimized with an ahead-of-time computed
        // index-to-filter map

        size_t fifo0_idx = 0; // FIFO0索引
        size_t fifo1_idx = 0; // FIFO1索引

        // Find the triggered subscription item based on header.FilterMatchIndex
        // it 表示迭代器，s 表示待匹配的CAN订阅项
        auto it = std::find_if(subscriptions_.begin(), subscriptions_.end(), [&](auto& s) {
            size_t current_idx = (s.fifo == 0 ? fifo0_idx : fifo1_idx)++; // 电流索引
            return (header.FilterMatchIndex == current_idx) && (s.fifo == fifo);
        });

        if (it == subscriptions_.end()) {
            continue;
        }

        it->callback(it->ctx, rxmsg);
    }
}

// Send a CAN message on the bus
// 发送消息，txmsg 表示待发送报文
bool ODriveCAN::send_message(const can_Message_t &txmsg) {
    if (HAL_CAN_GetError(handle_) != HAL_CAN_ERROR_NONE) {
        return false;
    }

    CAN_TxHeaderTypeDef header; // 头部
    header.StdId = txmsg.id;
    header.ExtId = txmsg.id;
    header.IDE = txmsg.isExt ? CAN_ID_EXT : CAN_ID_STD;
    header.RTR = CAN_RTR_DATA;
    header.DLC = txmsg.len;
    header.TransmitGlobalTime = FunctionalState::DISABLE;

    uint32_t retTxMailbox = 0; // 返回值发送邮箱
    if (!HAL_CAN_GetTxMailboxesFreeLevel(handle_)) {
        return false;
    }
    
    return HAL_CAN_AddTxMessage(handle_, &header, (uint8_t*)txmsg.buf, &retTxMailbox) == HAL_OK;
}

//void ODriveCAN::set_error(Error error) {
//    error_ |= error;
//}

// 订阅，filter 表示过滤条件，callback 表示回调函数，ctx 表示调用方传递的上下文，handle 表示句柄
bool ODriveCAN::subscribe(const MsgIdFilterSpecs& filter, on_can_message_cb_t callback, void* ctx, CanSubscription** handle) {
    // it 表示迭代器，subscription 表示订阅
    auto it = std::find_if(subscriptions_.begin(), subscriptions_.end(), [](auto& subscription) {
        return subscription.fifo == kCanFifoNone;
    });

    if (it == subscriptions_.end()) {
        return false; // all subscription slots in use
    }

    it->callback = callback;
    it->ctx = ctx;
    it->fifo = CAN_RX_FIFO0; // TODO: make customizable
    if (handle) {
        *handle = &*it;
    }

    bool is_extended = filter.id.index() == 1; // 是否扩展
    // 标识符
    uint32_t id = is_extended ?
                  ((std::get<1>(filter.id) << 3) | (1 << 2)) :
                  (std::get<0>(filter.id) << 21);
    // 位掩码或筛选掩码
    uint32_t mask = (is_extended ? (filter.mask << 3) : (filter.mask << 21))
                  | (1 << 2); // care about the is_extended bit

    CAN_FilterTypeDef hal_filter; // HAL滤波
    hal_filter.FilterActivation = ENABLE;
    hal_filter.FilterBank = &*it - &subscriptions_[0];
    hal_filter.FilterFIFOAssignment = it->fifo;
    hal_filter.FilterIdHigh = (id >> 16) & 0xffff;
    hal_filter.FilterIdLow = id & 0xffff;
    hal_filter.FilterMaskIdHigh = (mask >> 16) & 0xffff;
    hal_filter.FilterMaskIdLow = mask & 0xffff;
    hal_filter.FilterMode = CAN_FILTERMODE_IDMASK;
    hal_filter.FilterScale = CAN_FILTERSCALE_32BIT;

    if (HAL_CAN_ConfigFilter(handle_, &hal_filter) != HAL_OK) {
        return false;
    }
    return true;
}

// 取消订阅，handle 表示句柄
bool ODriveCAN::unsubscribe(CanSubscription* handle) {
    ODriveCanSubscription* subscription = static_cast<ODriveCanSubscription*>(handle); // 订阅
    if (subscription < subscriptions_.begin() || subscription >= subscriptions_.end()) {
        return false;
    }
    if (subscription->fifo != kCanFifoNone) {
        return false; // not in use
    }

    subscription->fifo = kCanFifoNone;

    CAN_FilterTypeDef hal_filter = {}; // HAL滤波
    hal_filter.FilterActivation = DISABLE;
    return HAL_CAN_ConfigFilter(handle_, &hal_filter) == HAL_OK;
}

// HALCAN发送邮箱0完成回调函数，hcan 为CAN句柄
void HAL_CAN_TxMailbox0CompleteCallback(CAN_HandleTypeDef *hcan) {
    HAL_CAN_DeactivateNotification(hcan, CAN_IT_TX_MAILBOX_EMPTY);
    osSemaphoreRelease(sem_can);
}
// HALCAN发送邮箱1完成回调函数，hcan 为CAN句柄
void HAL_CAN_TxMailbox1CompleteCallback(CAN_HandleTypeDef *hcan) {
    HAL_CAN_DeactivateNotification(hcan, CAN_IT_TX_MAILBOX_EMPTY);
    osSemaphoreRelease(sem_can);
}
// HALCAN发送邮箱2完成回调函数，hcan 为CAN句柄
void HAL_CAN_TxMailbox2CompleteCallback(CAN_HandleTypeDef *hcan) {
    HAL_CAN_DeactivateNotification(hcan, CAN_IT_TX_MAILBOX_EMPTY);
    osSemaphoreRelease(sem_can);
}
// HALCAN发送邮箱0中止回调函数，hcan 为CAN句柄
void HAL_CAN_TxMailbox0AbortCallback(CAN_HandleTypeDef *hcan) {}
// HALCAN发送邮箱1中止回调函数，hcan 为CAN句柄
void HAL_CAN_TxMailbox1AbortCallback(CAN_HandleTypeDef *hcan) {}
// HALCAN发送邮箱2中止回调函数，hcan 为CAN句柄
void HAL_CAN_TxMailbox2AbortCallback(CAN_HandleTypeDef *hcan) {}
// HALCAN接收FIFO0报文待处理回调函数，hcan 为CAN句柄
void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan) {
    HAL_CAN_DeactivateNotification(hcan, CAN_IT_RX_FIFO0_MSG_PENDING);
    osSemaphoreRelease(sem_can);
}
// HALCAN接收FIFO0全部回调函数，hcan 为CAN句柄
void HAL_CAN_RxFifo0FullCallback(CAN_HandleTypeDef *hcan) {
    HAL_CAN_DeactivateNotification(hcan, CAN_IT_RX_FIFO1_MSG_PENDING);
    osSemaphoreRelease(sem_can);
}
// HALCAN接收FIFO1报文待处理回调函数，hcan 为CAN句柄
void HAL_CAN_RxFifo1MsgPendingCallback(CAN_HandleTypeDef *hcan) {}
// HALCAN接收FIFO1全部回调函数，hcan 为CAN句柄
void HAL_CAN_RxFifo1FullCallback(CAN_HandleTypeDef *hcan) {}
// HALCAN休眠回调函数，hcan 为CAN句柄
void HAL_CAN_SleepCallback(CAN_HandleTypeDef *hcan) {}
// HALCAN唤醒上升从接收报文回调函数，hcan 为CAN句柄
void HAL_CAN_WakeUpFromRxMsgCallback(CAN_HandleTypeDef *hcan) {}

// HALCAN错误回调函数，hcan 为CAN句柄
void HAL_CAN_ErrorCallback(CAN_HandleTypeDef *hcan) {
    //HAL_CAN_ResetError(hcan);
}
