#ifndef __SPI_Device_H
#define __SPI_Device_H  /* 防止重复包含 SPI_Device.h */

#include "FreeRTOS_IncAll.h"
#include "main.h"
#include "stm32f1xx_hal.h"

extern SPI_HandleTypeDef hspi3;

#define SPI_iERR -1  /* SPI 操作失败 */
#define SPI_OK 0  /* SPI 操作成功 */
#define SPI_pERR NULL  /* 指针接口失败时的返回值 */
#define TxDataSize 100  /* 预留的发送长度（字节） */

/* 作用：保存 SPI 操作的返回状态 */
typedef int8_t SPI_Bool;

typedef struct SPI_Device *pSD;
/* 作用：封装 SPI 初始化、收发接口及私有数据 */
struct SPI_Device
{
	SPI_Bool (*Init)(pSD Device);
	SPI_Bool (*Send)(pSD Device,uint8_t *pData,uint16_t DataSize,uint32_t timeout_ms);
	SPI_Bool (*Recv)(pSD Device);
	SPI_Bool (*SendRecv)(pSD Device);
	void *pri_Datas;
};

typedef struct SPI_PriData *pSPD;
/* 作用：保存 SPI 句柄和 DMA 发送完成信号量 */
struct SPI_PriData
{
	SPI_HandleTypeDef *hspi;
	SemaphoreHandle_t tx_sem;
};

#endif
