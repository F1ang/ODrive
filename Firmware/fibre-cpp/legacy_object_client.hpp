#ifndef __FIBRE_LEGACY_OBJECT_MODEL_HPP
#define __FIBRE_LEGACY_OBJECT_MODEL_HPP

#include <fibre/async_stream.hpp>
#include <unordered_map>
#include <vector>
#include <memory>
#include <string>
#include <fibre/callback.hpp>
#include <fibre/cpp_utils.hpp> // std::variant and std::optional C++ backport
#include <fibre/fibre.hpp>

struct json_value;

namespace fibre {

struct EndpointOperationResult {
    StreamStatus status; // 状态
    const uint8_t* tx_end; // 发送区间的尾后位置
    uint8_t* rx_end; // 接收区间的尾后位置
};

// Lower 16 bits are the seqno. Upper 16 bits are all 1 for valid handles
// (such that seqno 0 doesn't cause the handle to be 0)
using EndpointOperationHandle = uint32_t;

struct LegacyProtocolPacketBased;

struct LegacyFibreArg {
    std::string name; // 名称
    std::string protocol_codec; // 协议编解码器
    std::string app_codec; // 应用编解码器
    size_t protocol_size; // 协议大小
    size_t app_size; // 应用大小
    size_t ep_num; // 端点编号
};

struct LegacyObject;

struct LegacyFunction : Function {
    // 初始化旧版函数实例，inputs 表示输入项，outputs 表示输出项
    LegacyFunction(std::vector<LegacyFibreArg> inputs, std::vector<LegacyFibreArg> outputs)
        : ep_num(0), obj_(nullptr), inputs(inputs), outputs(outputs) {}
    // 初始化旧版函数实例，ep_num 表示端点编号，obj 表示对象，inputs 表示输入项，outputs 表示输出项
    LegacyFunction(size_t ep_num, LegacyObject* obj, std::vector<LegacyFibreArg> inputs, std::vector<LegacyFibreArg> outputs)
        : ep_num(ep_num), obj_(obj), inputs(inputs), outputs(outputs) {}

    std::optional<CallBufferRelease>
    // 调用
    call(void**, CallBuffers, Callback<std::optional<CallBuffers>, CallBufferRelease>) final;

    size_t ep_num; // 端点编号 | 0 for property read/write/exchange functions
    LegacyObject* obj_; // 对象 | null for property read/write/exchange functions (all other functions are associated with one object only)
    std::vector<LegacyFibreArg> inputs; // 输入项
    std::vector<LegacyFibreArg> outputs; // 输出项
};

struct FibreInterface;
class LegacyObjectClient;

struct LegacyFibreAttribute {
    std::shared_ptr<LegacyObject> object; // 对象
};

struct FibreInterface {
    std::string name; // 名称
    std::unordered_map<std::string, LegacyFunction> functions; // 函数列表
    std::unordered_map<std::string, LegacyFibreAttribute> attributes; // 属性列表
};

struct LegacyObject {
    LegacyObjectClient* client; // 客户端
    size_t ep_num; // 端点编号
    std::shared_ptr<FibreInterface> intf; // 接口
    bool known_to_application; // 已知到应用
};

struct LegacyCallContext {
    LegacyFunction* func_; // 待调用的函数

    // 进度
    size_t progress = 0; //!< 0: expecting more tx data
                         //!< [1...n_inputs]: endpoint operations for sending inputs
                         //!< n_inputs + 1: trigger endpoint operation
                         //!< [n_inputs + 2, n_inputs + 2 + n_outputs]: endpoint operations for receiving outputs
                         //!< n_inputs + 3 + n_outputs: reporting outputs to application
                         
    EndpointOperationHandle op_handle_ = 0; // 操作句柄

    std::vector<uint8_t> tx_buf_; // 待发送数据缓冲区
    size_t tx_pos_ = 0; // 发送位置
    std::vector<uint8_t> rx_buf_; // 接收数据缓冲区
    size_t rx_pos_ = 0; // 接收位置

    const uint8_t* app_tx_end_; // 应用发送结束
    bufptr_t app_rx_buf_; // 应用接收缓冲区

    Callback<std::optional<CallBuffers>, CallBufferRelease> callback; // 回调函数
    std::optional<EndpointOperationResult> ep_result; // 端点结果

    LegacyObject* obj_; // 对象

    std::optional<CallBufferRelease>
    // 恢复从应用
    resume_from_app(CallBuffers, Callback<std::optional<CallBuffers>, CallBufferRelease>);

    void resume_from_protocol(EndpointOperationResult result); // 恢复从协议，result 表示操作结果

    struct ContinueWithProtocol {
        LegacyProtocolPacketBased* client; // 客户端
        size_t ep_num; // 端点编号
        cbufptr_t tx_buf; // 待发送数据缓冲区
        bufptr_t rx_buf; // 接收数据缓冲区
    };

    using ContinueWithApp = CallBufferRelease;
    using ResultFromProtocol = EndpointOperationResult;
    using ResultFromApp = CallBuffers;
    struct InternalError {};

    // Returns control either to the application or to the next endpoint operation
    std::variant<ContinueWithApp, ContinueWithProtocol, InternalError> get_next_task(std::variant<ResultFromApp, ResultFromProtocol> continue_from); // 获取下一项任务，continue_from 表示继续从
};

class LegacyObjectClient {
public:
    // 初始化旧版对象客户端实例，protocol 表示协议
    LegacyObjectClient(LegacyProtocolPacketBased* protocol) : protocol_(protocol) {}

    // 启动旧版对象客户端，on_found_root_object 表示发现远端根对象时调用的回调
    // on_lost_root_object 表示远端根对象断开时调用的回调
    void start(Callback<void, LegacyObjectClient*, std::shared_ptr<LegacyObject>> on_found_root_object, Callback<void, LegacyObjectClient*, std::shared_ptr<LegacyObject>> on_lost_root_object);
    bool transcode(cbufptr_t src, bufptr_t dst, std::string src_codec, std::string dst_codec); // 转码，src 表示来源，dst 表示目标，src_codec 表示来源编解码器，dst_codec 表示目标编解码器

    // For direct access by LegacyProtocolPacketBased and libfibre.cpp
    uint16_t json_crc_ = 0; // 接口描述的CRC校验值
    Callback<void, LegacyObjectClient*, std::shared_ptr<LegacyObject>> on_lost_root_object_; // 远端根对象断开时调用的回调
    std::shared_ptr<LegacyObject> root_obj_; // 根对象
    std::vector<std::shared_ptr<LegacyObject>> objects_; // 对象列表
    void* user_data_; // 用户数据 | used by libfibre to store the libfibre context pointer
    LegacyProtocolPacketBased* protocol_; // 协议

private:
    std::shared_ptr<FibreInterface> get_property_interfaces(std::string codec, bool write); // 获取属性接口，codec 表示编解码器，write 表示写入
    std::shared_ptr<LegacyObject> load_object(json_value list_val); // 加载对象，list_val 表示列表数值
    void receive_more_json(); // 接收更多JSON
    void on_received_json(EndpointOperationResult result); // 已接收JSON时的回调，result 表示操作结果

    Callback<void, LegacyObjectClient*, std::shared_ptr<LegacyObject>> on_found_root_object_; // 发现远端根对象时调用的回调
    uint8_t tx_buf_[4] = {0xff, 0xff, 0xff, 0xff}; // 待发送数据缓冲区
    EndpointOperationHandle op_handle_ = 0; // 操作句柄
    std::vector<uint8_t> json_; // 接口描述的JSON数据
    //std::vector<LegacyCallContext*> pending_calls_;
    // 读写属性接口
    std::unordered_map<std::string, std::shared_ptr<FibreInterface>> rw_property_interfaces;
    std::unordered_map<std::string, std::shared_ptr<FibreInterface>> ro_property_interfaces; // 只读属性接口
};

}

#endif // __FIBRE_LEGACY_OBJECT_MODEL_HPP