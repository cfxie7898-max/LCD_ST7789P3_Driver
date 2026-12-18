#ifndef __LCD_Device_H
#define __LCD_Device_H  /* 防止重复包含 LCD_Device.h */

#include "SPI_Device.h"

typedef struct LCD_Device *pD_LCD;
/* 作用：封装 LCD 的初始化、命令发送、数据发送接口及私有数据 */
struct LCD_Device
{
	int8_t (*Init)(pD_LCD Device);
	int8_t (*SendCommand)(pD_LCD Device,uint8_t Command);
	int8_t (*SendDatas)(pD_LCD Device,uint8_t *TX_Datas,uint32_t size);
	void *pri_Datas;
};

typedef struct LCD_PriData *pPD_LCD;
/* 作用：保存 LCD 使用的 SPI 设备指针 */
struct LCD_PriData
{
	pSD spi_device;
};

#endif
