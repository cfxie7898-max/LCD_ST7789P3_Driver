#include "SPI_Device.h"

struct SPI_PriData stm32_spi3_datas;
struct SPI_Device stm32_spi3_device;

/*
作用：创建用于通知 DMA 发送完成的二值信号量
参数1：Device，SPI 设备指针
返回值：成功返回 SPI_OK，失败返回 SPI_iERR
*/
static SPI_Bool SPI_Init(pSD Device)
{
	pSPD Data = (pSPD)Device->pri_Datas;  /* 获取当前 SPI 设备的私有数据 */
	Data->tx_sem = xSemaphoreCreateBinary();  /* 创建初始为空的二值信号量 */
	if(Data->tx_sem == NULL)
		return SPI_iERR;
	else
		return SPI_OK;
}

/*
作用：启动 SPI DMA 发送并等待完成信号量
参数1：Device，SPI 设备指针
参数2：pData，待发送数据的首地址
参数3：DataSize，发送字节数
参数4：timeout_ms，等待发送完成的超时时间（毫秒）
返回值：发送完成返回 SPI_OK，启动失败或等待超时返回 SPI_iERR
*/
static SPI_Bool SPI_Send(pSD Device,uint8_t *pData,uint16_t DataSize,uint32_t timeout_ms)
{
	pSPD Data = (pSPD)Device->pri_Datas;  /* 获取 SPI 私有数据，供 DMA 发送和等待信号量使用 */

	if (HAL_SPI_Transmit_DMA(Data->hspi, pData,DataSize) != HAL_OK)
	{
			return SPI_iERR;
	}

	if (xSemaphoreTake(Data->tx_sem,
										 pdMS_TO_TICKS(timeout_ms)) == pdTRUE)
	{
			return SPI_OK;
	}

	return SPI_iERR;
}

/*
作用：预留 SPI 接收接口，当前未实现
参数1：Device，SPI 设备指针
返回值：固定返回 SPI_iERR
*/
static SPI_Bool SPI_Recv(pSD Device)
{
	return SPI_iERR;
}

/*
作用：预留 SPI 同时收发接口，当前未实现
参数1：Device，SPI 设备指针
返回值：固定返回 SPI_iERR
*/
static SPI_Bool SPI_SendRecv(pSD Device)
{
	return SPI_iERR;
}

/*
作用：在 SPI3 发送完成中断中通知等待任务
参数1：hspi，触发回调的 SPI 句柄
返回值：无
*/
void HAL_SPI_TxCpltCallback(SPI_HandleTypeDef *hspi)
{
	pSPD Data;
	BaseType_t xHigher = pdFALSE;  /* 默认没有更高优先级的任务被唤醒 */
	if(hspi == &hspi3)
	{
		Data = &stm32_spi3_datas;  /* 定位 SPI3 的发送完成信号量 */
		xSemaphoreGiveFromISR(Data->tx_sem,xHigher);
	}
	portYIELD_FROM_ISR(xHigher);
}

/* 作用：将 SPI3 私有数据绑定到 HAL 句柄 hspi3 */
struct SPI_PriData stm32_spi3_datas =
{
	.hspi = hspi3
};

/* 作用：为 SPI3 设备配置操作接口和私有数据 */
struct SPI_Device stm32_spi3_device =
{
	.Init = SPI_Init,
	.Recv = SPI_Recv,
	.Send = SPI_Send,
	.SendRecv = SPI_SendRecv,
	.pri_Datas = (void *)&stm32_spi3_datas
};
