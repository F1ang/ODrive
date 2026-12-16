#ifndef __STM32_SPI_ARBITER_HPP
#define __STM32_SPI_ARBITER_HPP

#include "stm32_gpio.hpp"

#include <spi.h>

class Stm32SpiArbiter
{
public:
    struct SpiTask {
        SPI_InitTypeDef config; // 配置
        Stm32Gpio ncs_gpio; // 低有效片选GPIO
        const uint8_t *tx_buf; // 待发送数据缓冲区
        uint8_t *rx_buf; // 接收数据缓冲区
        size_t length; // 长度
        void (*on_complete)(void *, bool); // 完成时的回调
        void *on_complete_ctx; // 完成上下文时的回调
        bool is_in_use = false; // 是否in使用
        struct SpiTask *next; // 下一项
    };

    // 初始化STM32SPI仲裁器实例，hspi 为SPI外设句柄
    Stm32SpiArbiter(SPI_HandleTypeDef *hspi)
        : hspi_(hspi)
    {
    }

    /**
     * Reserves the task for the caller if it's not in use currently.
     *
     * This can be used by the caller to ensure that the task structure is not
     * overwritten while it's in use in a preceding transfer.
     *
     * Example:
     *
     *     if (acquire_task(&task)) {
     *         transfer_async(&task)
     *     }
     *
     * A call to release_task() makes the task available for use again.
     */
    static bool acquire_task(SpiTask *task); // 获取任务，task 表示任务

    /**
     * Releases the task so that the next call to `acquire_task()` returns true.
     * This should usually be called inside the on_complete() callback after
     * the rx buffer has been processed.
     */
    static void release_task(SpiTask *task); // 释放任务，task 表示任务

    /**
     * @brief Enqueues a non-blocking transfer.
     *
     * Once the transfer completes, fails or is aborted, the callback is invoked.
     *
     * This function is thread-safe with respect to all other public functions
     * of this class.
     *
     * @param task: Contains all configuration data for this transfer.
     *        The struct pointed to by this argument must remain valid and
     *        unmodified until the completion callback is invoked.
     */
    void transfer_async(SpiTask *task); // 传输异步，task 表示任务

    /**
     * @brief Executes a blocking transfer.
     *
     * If the SPI is busy this function waits until it becomes available or
     * the specified timeout passes, whichever comes first.
     *
     * Returns true on successful transfer or false otherwise.
     *
     * This function is thread-safe with respect to all other public functions
     * of this class.
     *
     * @param config: The SPI configuration to apply for this transfer.
     * @param ncs_gpio: The active low GPIO to actuate during this transfer.
     * @param tx_buf: Buffer for the outgoing data to be sent. Can be null unless
     *        rx_buf is null too.
     * @param rx_buf: Buffer for the incoming data to be sent. Can be null unless
     *        tx_buf is null too.
     */
    // 传输，config 表示配置，ncs_gpio 表示低有效片选GPIO，tx_buf 表示待发送数据缓冲区
    // rx_buf 表示接收数据缓冲区，length 表示长度，timeout_ms 表示超时毫秒
    bool transfer(SPI_InitTypeDef config, Stm32Gpio ncs_gpio, const uint8_t *tx_buf, uint8_t *rx_buf, size_t length, uint32_t timeout_ms);

    /**
     * @brief Completion method to be called from HAL_SPI_TxCpltCallback,
     * HAL_SPI_RxCpltCallback and HAL_SPI_TxRxCpltCallback.
     */
    void on_complete(); // 完成时的回调

private:
    bool start(); // 启动STM32SPI仲裁器

    SPI_HandleTypeDef *hspi_; // SPI外设句柄
    SpiTask *task_list_ = nullptr; // 任务列表
};

#endif // __STM32_SPI_ARBITER_HPP