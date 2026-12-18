#include "LCD_Device.h"

extern struct SPI_PriData stm32_spi3_datas;
extern struct SPI_Device stm32_spi3_device;

/*
作用：拉高引脚，打开 LCD 背光
参数：无
返回值：无
*/
static void SET_LCDBackboard_Pin(void)
{
	HAL_GPIO_WritePin(LCD_Backboard_GPIO_Port,LCD_Backboard_Pin,GPIO_PIN_SET);
}

/*
作用：拉低引脚，关闭 LCD 背光
参数：无
返回值：无
*/
static void RESET_LCDBackboard_Pin(void)
{
	HAL_GPIO_WritePin(LCD_Backboard_GPIO_Port,LCD_Backboard_Pin,GPIO_PIN_RESET);
}

/*
作用：拉高引脚，选择 LCD 数据模式
参数：无
返回值：无
*/
static void SET_LCDRS_Pin(void)
{
	HAL_GPIO_WritePin(LCD_RS_GPIO_Port,LCD_RS_Pin,GPIO_PIN_SET);
}

/*
作用：拉低引脚，选择 LCD 命令模式
参数：无
返回值：无
*/
static void RESET_LCDRS_Pin(void)
{
	HAL_GPIO_WritePin(LCD_RS_GPIO_Port,LCD_RS_Pin,GPIO_PIN_RESET);
}

/*
作用：拉高引脚，释放 LCD 复位信号
参数：无
返回值：无
*/
static void SET_LCDRST_Pin(void)
{
	HAL_GPIO_WritePin(LCD_RST_GPIO_Port,LCD_RST_Pin,GPIO_PIN_SET);
}

/*
作用：拉低引脚，使 LCD 进入复位状态
参数：无
返回值：无
*/
static void RESET_LCDRST_Pin(void)
{
	HAL_GPIO_WritePin(LCD_RST_GPIO_Port,LCD_RST_Pin,GPIO_PIN_RESET);
}

/*
作用：拉高引脚，取消 LCD 片选
参数：无
返回值：无
*/
static void SET_LCDNSS_Pin(void)
{
	HAL_GPIO_WritePin(LCD_NSS_GPIO_Port,LCD_NSS_Pin,GPIO_PIN_SET);
}

/*
作用：拉低引脚，选中 LCD
参数：无
返回值：无
*/
static void RESET_LCDNSS_Pin(void)
{
	HAL_GPIO_WritePin(LCD_NSS_GPIO_Port,LCD_NSS_Pin,GPIO_PIN_RESET);
}

/*
作用：复位屏幕，设置 RGB565 格式，清为白色并开启背光
参数1：Device，LCD 设备指针
返回值：成功返回 0，检测到发送失败时返回 -1
*/
int8_t LCD_Init(pD_LCD Device)
{
	pPD_LCD Datas = (pPD_LCD)Device->pri_Datas;  /* 获取 LCD 私有数据 */
	pSD SPI_Device = (pSD)Datas->spi_device;  /* 获取 LCD 使用的 SPI 设备 */
	SPI_Device->Init(SPI_Device);
	
	uint8_t TX[4] = {0x55,0x00,0x00,0x00};  /* 存放像素格式和方向参数，随后复用为地址缓冲区 */
	
	/*取消片选*/
	SET_LCDNSS_Pin();
	/*关闭背光*/
	RESET_LCDBackboard_Pin();
	/*reset*/
	RESET_LCDRST_Pin();
	vTaskDelay(pdMS_TO_TICKS(20));
	SET_LCDRST_Pin();
	vTaskDelay(pdMS_TO_TICKS(150));
	/*退出休眠*/
	Device->SendCommand(Device,0x11);
	vTaskDelay(pdMS_TO_TICKS(150));
	/*设置RGB565*/
	Device->SendCommand(Device,0x3A);
	Device->SendDatas(Device,TX,1);
	/*行列不交换*/
	Device->SendCommand(Device,0x36);
	Device->SendDatas(Device,(TX + 1),1);
	/*列地址0-239*/
	TX[0] = 0x00;TX[1] = 0x00;TX[2] = 0x00;TX[3] = 0xEF;
	Device->SendCommand(Device,0x2A);
	Device->SendDatas(Device,TX,4);
	/*行地址0-319*/
	TX[0] = 0x00;TX[1] = 0x00;TX[2] = 0x01;TX[3] = 0x3F;
	Device->SendCommand(Device,0x2B);
	Device->SendDatas(Device,TX,4);	
	/*写白色*/
	static uint8_t White[240 * 2];  /* 缓存一行 240 个 RGB565 像素 */

	for(int i = 0; i < sizeof(White); i++)
	{
			White[i] = 0xFF;  /* 将每个像素的两个字节都填为 0xFF */
	}

				/* 开始写入显存 */
	if(Device->SendCommand(Device, 0x2C) != SPI_OK)
			return SPI_iERR;

				/* 连续发送320行 */
	for(int i = 0; i < 320; i++)
	{
			if(Device->SendDatas(Device, White, sizeof(White))
				 != SPI_OK)
			{
					return SPI_iERR;
			}
	}
	/*开启显示*/
	if(Device->SendCommand(Device,0x29) == 0)
	{
		SET_LCDBackboard_Pin();
		return 0;
	}
	else
		return -1;
}

/*
作用：向 LCD 发送一个命令字节
参数1：Device，LCD 设备指针
参数2：Command，LCD 命令码
返回值：成功返回 SPI_OK，失败返回 SPI_iERR
*/
int8_t LCD_SendCommand(pD_LCD Device, uint8_t Command)
{
	pPD_LCD Datas = (pPD_LCD)Device->pri_Datas;  /* 获取 LCD 私有数据 */
	pSD SPI_Device = Datas->spi_device;  /* 获取发送命令的 SPI 设备 */

	static uint8_t TX_Data[1];  /* 保存 DMA 要发送的单字节命令 */
	int8_t ret;  /* 记录命令发送结果 */

	TX_Data[0] = Command;

	RESET_LCDRS_Pin();     // 命令模式
	RESET_LCDNSS_Pin();    // 选中LCD

	ret = SPI_Device->Send(SPI_Device,TX_Data,sizeof(TX_Data),100);

	SET_LCDNSS_Pin();      // 取消片选

	return ret;
}

/*
作用：将 LCD 参数或像素数据分块发送
参数1：Device，LCD 设备指针
参数2：TX_Datas，发送缓冲区首地址
参数3：size，发送的总字节数
返回值：成功返回 SPI_OK，失败返回 SPI_iERR
*/
int8_t LCD_SendDatas(pD_LCD Device,uint8_t *TX_Datas,uint32_t size)
{
    pPD_LCD Datas = Device->pri_Datas;  /* 获取 LCD 私有数据 */
    pSD SPI_Device = Datas->spi_device;  /* 获取发送数据的 SPI 设备 */

    int8_t ret = SPI_OK;  /* 默认成功，发送失败时保留错误码 */

    SET_LCDRS_Pin();
    RESET_LCDNSS_Pin();

    while(size > 0U)
    {
        // 每次最多发送4096字节
        uint16_t len = (size > 4096U) ? 4096U : (uint16_t)size;  /* 本次实际发送的字节数 */

        ret = SPI_Device->Send(SPI_Device,TX_Datas,len,100);

        if(ret != SPI_OK)
            break;

        TX_Datas += len;    // 移动数据指针
        size -= len;        // 减去已发送的数据量
    }
		
    SET_LCDNSS_Pin();
    return ret;
}

/* 作用：将 LCD 的通信接口绑定到 SPI3 */
struct LCD_PriData stm32_lcd_pridatas =
{
	.spi_device = &stm32_spi3_device
};

/* 作用：为默认 LCD 设备配置操作接口和私有数据 */
struct LCD_Device stm32_lcd_device =
{
	.Init = LCD_Init,
	.SendCommand = LCD_SendCommand,
	.SendDatas = LCD_SendDatas,
	.pri_Datas = (void *)&stm32_lcd_pridatas
};
