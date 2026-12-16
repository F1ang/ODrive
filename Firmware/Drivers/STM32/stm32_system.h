#ifndef __STM32_SYSTEM_H
#define __STM32_SYSTEM_H

#if defined(STM32F405xx)
#include <stm32f405xx.h>
#elif defined(STM32F722xx)
#include <stm32f722xx.h>
#else
#error "unknown STM32 microcontroller"
#endif

// C/C++ definitions

#ifdef __cplusplus
extern "C" {
#endif

// Uncomment the following line to sacrifice 1kB of RAM for the ability to
// monitor the number of times each interrupt fires.
// #define ENABLE_IRQ_COUNTER

#ifdef ENABLE_IRQ_COUNTER
extern uint32_t irq_counters[]; // 中断计数器
#define COUNT_IRQ(irqn) (++irq_counters[irqn + 14]) // 计数中断
#define GET_IRQ_COUNTER(irqn) irq_counters[irqn + 14] // 获取中断计数器
#else
#define COUNT_IRQ(irqn) ((void)0) // 计数中断
#define GET_IRQ_COUNTER(irqn) 0 // 获取中断计数器
#endif

// CPU进入临界
static inline uint32_t cpu_enter_critical()
{
    uint32_t primask = __get_PRIMASK(); // 取自 __get_PRIMASK()
    __disable_irq();
    return primask;
}

// CPU退出临界，priority_mask 表示优先级掩码
static inline void cpu_exit_critical(uint32_t priority_mask)
{
    __set_PRIMASK(priority_mask);
}

#ifdef __cplusplus
}
#endif

// C++ only definitions

#ifdef __cplusplus

struct CriticalSectionContext {
    CriticalSectionContext(const CriticalSectionContext &) = delete; // 初始化临界区段上下文实例
    CriticalSectionContext(const CriticalSectionContext &&) = delete; // 初始化临界区段上下文实例
    void operator=(const CriticalSectionContext &) = delete;
    void operator=(const CriticalSectionContext &&) = delete;
    operator bool()
    {
        return true;
    };
    // 初始化临界区段上下文实例
    CriticalSectionContext()
        : mask_(cpu_enter_critical())
    {
    }
    // 释放临界区段上下文实例持有的资源
    ~CriticalSectionContext()
    {
        cpu_exit_critical(mask_);
    }
    uint32_t mask_; // 位掩码或筛选掩码
    bool exit_ = false; // 退出
};

#ifdef __clang__
#define CRITICAL_SECTION() \
    for (CriticalSectionContext __critical_section_context; !__critical_section_context.exit_; __critical_section_context.exit_ = true)
#else
#define CRITICAL_SECTION() if (CriticalSectionContext __critical_section_context{})
#endif

#endif

#endif // __STM32_SYSTEM_H