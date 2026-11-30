#ifndef __CURRENT_LIMITER_HPP
#define __CURRENT_LIMITER_HPP

class CurrentLimiter {
public:
    virtual ~CurrentLimiter() = default; // 释放电流限制器实例持有的资源
    virtual float get_current_limit(float base_current_lim) const = 0; // 返回当前允许的电流上限，base_current_lim 表示基准电流限值
};

#endif // __CURRENT_LIMITER_HPP
