#ifndef __CALLBACK_HPP
#define __CALLBACK_HPP

#include <stdlib.h>
#include <typeinfo>
#include <tuple>
#include <functional>
#include <type_traits>

namespace fibre {

namespace detail {
template<typename T> struct get_default { static T val() { return {}; } }; // 数值
template<> struct get_default<void> { static void val() {} }; // 数值
}

template<typename TRet, typename ... TArgs>
class Callback {
public:
    // 回调函数
    Callback() : cb_(nullptr), ctx_(nullptr) {}
    // 回调函数
    Callback(std::nullptr_t) : cb_(nullptr), ctx_(nullptr) {}
    // 回调函数，初始化回调实例，ctx 表示调用方传递的上下文
    Callback(TRet(*callback)(void*, TArgs...), void* ctx) :
        cb_(callback), ctx_(ctx) {}

    /**
     * @brief Creates a copy of another Callback instance.
     * 
     * This is only works it the other callback has identical template parameters.
     * This constructor is templated so that construction from an incompatible
     * callback gives a useful error message.
     */
    //template<typename TRetOther, typename ... TArgsOther>
    //Callback(const Callback<TRetOther, TArgsOther...>& other) : cb_(other.cb_), ctx_(other.ctx_) {
    //    static_assert(std::is_same<Callback<TRetOther, TArgsOther...>, Callback>::value, "incompatible callback type");
    //}

    // 回调函数，other 表示另一个对象
    Callback(const Callback& other) : cb_(other.cb_), ctx_(other.ctx_) {}

    // If you get a compile error "[...] invokes a deleted function" that points
    // here then you're probably trying to assign a Callback with incompatible
    // template arguments to another Callback.
    template<typename TRetOther, typename ... TArgsOther>
    Callback(const Callback<TRetOther, TArgsOther...>& other) = delete; // 回调函数，other 表示另一个对象

    /**
     * @brief Constructs a callback object from a functor. The functor must
     * remain allocated throughout the lifetime of the Callback.
     */
    template<typename TFunc>
    // 回调函数，func 表示待调用的函数
    Callback(const TFunc& func) :
        // 调用方传递的上下文
        cb_([](void* ctx, TArgs...args){
            return (*(const TFunc*)ctx)(args...);
        }), ctx_((void*)&func) {}

    operator bool() {
        return cb_;
    }
    
    // 调用
    TRet invoke(TArgs ... arg) const {
        if (cb_) {
            return (*cb_)(ctx_, arg...);
        }
        return detail::get_default<TRet>::val();
    }

    // 调用与清除
    TRet invoke_and_clear(TArgs ... arg) {
        void* ctx = ctx_; // 调用方传递的上下文
        auto cb = cb_; // 回调
        ctx_ = nullptr;
        cb_ = nullptr;
        if (cb) {
            return (*cb)(ctx, arg...);
        }
        return detail::get_default<TRet>::val();
    }

    typedef TRet(*cb_t)(void*, TArgs...);
    // 获取指针
    cb_t get_ptr() { return cb_; }
    // 获取调用方传递的上下文
    void* get_ctx() { return ctx_; }

private:
    TRet(*cb_)(void*, TArgs...); // 回调
    void* ctx_; // 调用方传递的上下文
};

template<typename _TRet, typename _TObj, typename ... _TArgs>
struct function_traits {
    using TRet = _TRet;
    using TArgs = std::tuple<_TArgs...>;
    using TObj = _TObj;
};

template<typename _TRet, typename _TObj, typename ... _TArgs>
// 创建函数类型特征
function_traits<_TRet, _TObj, _TArgs...> make_function_traits(_TRet (_TObj::*)(_TArgs...)) {
    return {};
}

// 绑定到回调的编译期函数或成员指针
template<typename T1, T1 T2, typename T3, typename T4, typename T5>
struct MemberCallback;

// 待调用的函数
template<typename T, T func, typename TObj, typename TRes, typename ... TArgs>
struct MemberCallback<T, func, TObj, TRes, std::tuple<TArgs...>> {
    using cb_t = Callback<TRes, TArgs...>;
    // 使用，obj 表示对象
    static cb_t with(TObj* obj) {
        // 对象
        return cb_t{[](void* obj, TArgs... arg) {
            return (((TObj*)obj)->*func)(arg...);
        }, obj};
    }
};

// 待调用的函数
template<typename T, T func,
         typename TTraits = decltype(make_function_traits(func)),
         typename MemCb = MemberCallback<T, func, typename TTraits::TObj, typename TTraits::TRet, typename TTraits::TArgs>>
// 创建回调函数，obj 表示对象
typename MemCb::cb_t make_callback(typename TTraits::TObj* obj) {
    return MemCb::with(obj);
}

// 成员回调
#define MEMBER_CB(obj, func) \
    fibre::make_callback< \
        decltype(&std::remove_reference_t<decltype(*obj)>::func), \
        &std::remove_reference_t<decltype(*obj)>::func \
    >(obj)

}

#endif // __CALLBACK_HPP