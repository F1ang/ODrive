/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __NVM_H
#define __NVM_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include <stdint.h>
#include <stdlib.h>

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported variables --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
/* Exported functions --------------------------------------------------------*/

int NVM_init(void); // 非易失存储初始化
int NVM_erase(void); // 非易失存储擦除
size_t NVM_get_max_read_length(void); // 非易失存储获取最大读取长度
size_t NVM_get_max_write_length(void); // 非易失存储获取最大写入长度
int NVM_read(size_t offset, uint8_t *data, size_t length); // 非易失存储读取，offset 表示偏移，data 表示数据，length 表示长度
int NVM_start_write(size_t length); // 非易失存储启动写入，length 表示长度
int NVM_write(size_t offset, uint8_t *data, size_t length); // 非易失存储写入，offset 表示偏移，data 表示数据，length 表示长度
int NVM_commit(void); // 非易失存储提交
void NVM_demo(void); // 非易失存储示例

#ifdef __cplusplus
}
#endif

#endif //__NVM_H