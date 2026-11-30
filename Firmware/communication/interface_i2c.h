#ifndef __INTERFACE_I2C_HPP
#define __INTERFACE_I2C_HPP

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

struct I2CStats_t {
    uint8_t addr; // 地址
    uint32_t addr_match_cnt; // 地址匹配计数
    uint32_t rx_cnt; // 接收计数
    uint32_t error_cnt; // 错误计数
};

extern I2CStats_t i2c_stats_; // i2c统计

void start_i2c_server(void); // 启动i2c服务端

#ifdef __cplusplus
}
#endif

#endif // __INTERFACE_I2C_HPP
