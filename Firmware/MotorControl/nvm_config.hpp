/*
 * Convenience functions to load and store multiple objects from and to NVM.
 *
 * The NVM stores consecutive one-to-one copies of arbitrary objects.
 * The types of these objects are passed as template arguments to Config<Ts...>.
 */

/* Includes ------------------------------------------------------------------*/

#include <stdint.h>
#include <stdlib.h>

#include <Drivers/STM32/stm32_nvm.h>
#include <fibre/../../crc.hpp>

/* Private defines -----------------------------------------------------------*/
#define CONFIG_CRC16_INIT 0xabcd // 配置CRC16初始化
#define CONFIG_CRC16_POLYNOMIAL 0x3d65 // 配置CRC16多项式

/* Private macros ------------------------------------------------------------*/
/* Private typedef -----------------------------------------------------------*/
/* Global constant data ------------------------------------------------------*/
/* Global variables ----------------------------------------------------------*/
/* Private constant data -----------------------------------------------------*/

// IMPORTANT: if you change, reorder or otherwise modify any of the fields in
// the config structs without changing its total length, make sure to increment this number:
static constexpr uint16_t config_version = 0x0001; // 配置版本

/* Private variables ---------------------------------------------------------*/
/* Private function prototypes -----------------------------------------------*/
/* Function implementations --------------------------------------------------*/

/**
 * @brief Manages configuration load and store operations from and to NVM
 *
 * Usage:
 *  1. start_load()
 *  2. read() (as often needed)
 *  3. finish_load() (to see if all reads were successful and the CRC in the end is valid)
 *
 *  1. prepare_store()
 *  2. write() (as often as needed)
 *  3. start_store()
 *  4. write() (same sequence as before)
 *  5. finish_store()
 *
 * The two store passes are required in order to measure the size on the first
 * pass. If the size increases between the first and second pass, finish_store()
 * will return an error.
 */
class ConfigManager
{
public:
    /**
     * @brief Starts a load operation. This can be called at any time, even half
     * way through a previous load operation.
     */
    bool start_load()
    {
        if (NVM_init() != 0) {
            return (load_state = kLoadStateFailed), false;
        }
        load_offset = 0;
        load_crc16 = CONFIG_CRC16_INIT ^ config_version;
        load_state = kLoadStateInProgress;
        return true;
    }

    /**
     * @brief Loads the next chunk from NVM.
     * Note that this may return true even if invalid data was read. The user
     * will know the final verdict by the return value of finish_load().
     */
    template <typename T>
    // 读取flash数据
    bool read(T *val)
    {
        if (load_state != 1) {
            return (load_state = kLoadStateFailed), false;
        }
        size_t size = sizeof(T); // 大小
        if (NVM_read(load_offset, (uint8_t *)val, size) != 0)
            return (load_state = kLoadStateFailed), false;
        load_crc16 = calc_crc16<CONFIG_CRC16_POLYNOMIAL>(load_crc16, (uint8_t *)val, size);
        load_offset += size;
        return true;
    }

    /**
     * @brief Checks the final state of the load operation.
     * If this function returns false, it is possible that previous read()
     * operations actually returned garbage.
     */
    // 校验flash数据
    bool finish_load(size_t *occupied_size)
    {
        if (occupied_size) {
            *occupied_size = load_offset + 2;
        }

        uint16_t crc16_calculated = load_crc16; // CRC16计算所得
        uint16_t crc16_loaded; // CRC16已加载
        if (!read(&crc16_loaded)) {
            return (load_state = kLoadStateFailed), false;
        }
        bool result = (load_state == 1) && (crc16_loaded == crc16_calculated); // 操作结果
        load_state = kLoadStateIdle;
        return result;
    }

    /**
     * @brief Starts preparation of a new store operation.
     */
    // 准备保存
    bool prepare_store()
    {
        if (store_state != kStoreStateIdle) {
            // it might be possible to restart the store process from other states but let's be safe
            return (store_state = kStoreStateFailed), false;
        }
        store_offset = 0;
        store_crc16 = CONFIG_CRC16_INIT ^ config_version;
        store_state = kStoreStatePreparing;
        return true;
    }

    template <typename T>
    // 写入，val 表示数值
    bool write(T *val)
    {
        if (store_state == kStoreStateInProgress) {
            if (NVM_write(store_offset, (uint8_t *)val, sizeof(T)) != 0) {
                return (store_state = kStoreStateFailed), false;
            }
        } else if (store_state != kStoreStatePreparing) {
            return (store_state = kStoreStateFailed), false;
        }
        store_crc16 = calc_crc16<CONFIG_CRC16_POLYNOMIAL>(store_crc16, (uint8_t *)val, sizeof(T));
        store_offset += sizeof(T);
        return true;
    }

    /**
     * @brief Finishes the prepare pass and starts the actual store pass.
     */
    // 启动保存，occupied_size 表示已占用大小
    bool start_store(size_t *occupied_size)
    {
        if (occupied_size) {
            *occupied_size = store_offset + 2;
        }

        if (store_state != kStoreStatePreparing) {
            return (store_state = kStoreStateFailed), false;
        }
        store_offset += 2; // account for CRC16
        if (store_offset > NVM_get_max_write_length()) {
            return (store_state = kStoreStateFailed), false;
        }
        if (NVM_start_write(store_offset) != 0) {
            return (store_state = kStoreStateFailed), false;
        }
        store_offset = 0;
        store_crc16 = CONFIG_CRC16_INIT ^ config_version;
        store_state = kStoreStateInProgress;
        return true;
    }

    /**
     * @brief Commits the store operation.
     * If this function succeeds, the new configuration was successfully saved.
     * If this function fails, the old configuration was not touched.
     */
    // 完成保存
    bool finish_store()
    {
        uint16_t crc16 = store_crc16; // 累积计算的16位CRC校验值
        if (!write(&crc16)) {
            return (store_state = kStoreStateFailed), false;
        }
        if (NVM_commit() != 0) {
            return (store_state = kStoreStateFailed), false;
        }
        store_state = kStoreStateIdle;
        return true;
    }

    enum {
        kLoadStateIdle = 0, // k加载状态空闲
        kLoadStateInProgress = 1, // k加载状态In进度
        kLoadStateFailed = 2 // k加载状态失败
        // 加载状态
    } load_state = kLoadStateIdle;
    size_t load_offset; // 加载偏移
    size_t load_crc16; // 加载CRC16

    enum {
        kStoreStateIdle = 0, // k保存状态空闲
        kStoreStatePreparing = 1, // k保存状态准备中
        kStoreStateInProgress = 2, // k保存状态In进度
        kStoreStateFailed = 3 // k保存状态失败
        // 保存状态
    } store_state = kStoreStateIdle;
    size_t store_offset; // 保存偏移
    size_t store_crc16; // 保存CRC16
};
