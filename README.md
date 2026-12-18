# ST7789P3 彩屏驱动 · STM32 HAL + FreeRTOS

面向 **240 × 320 竖屏** 的 C 语言驱动。通过 SPI3 和 DMA 发送 RGB565 像素，支持矩形填色、8×16 ASCII 字符、整数、浮点数、彩色图片和单色点阵。仓库附带 Windows 图片取模工具和 FreeRTOS V11.1.0 内核源码。

<p align="center">
  <img src="./download.png" width="240" height="240" alt="随仓库提供的 240×240 蓝底角色示例图">
  <br>示例素材 · 240 × 240 像素 · 屏幕居中坐标 (0, 40)
</p>

## 接入前先看

本仓库提供驱动源码和示例素材。请准备带有 STM32F1 HAL、CMSIS、启动文件、`main.h` 和外设初始化代码的工程。下文以 STM32F103RC 和 Keil AC6 为例。

## 1. 添加文件

| 路径 | 用途 |
| --- | --- |
| [Device/LCD_Driver.h](Device/LCD_Driver.h) 和 [LCD_Driver.c](Device/LCD_Driver.c) | 应用层显示接口、窗口与像素绘制 |
| [Device/LCD_Device.c](Device/LCD_Device.c) | 复位、初始化、命令和数据发送 |
| [Device/SPI_Device.c](Device/SPI_Device.c) | SPI3 DMA 发送、完成中断与信号量 |
| [Device/LCD_Font.h](Device/LCD_Font.h) | ASCII 0x20～0x7E 共 95 个可打印字符 |
| [Device/img_download.h](Device/img_download.h) | 示例图的 RGB565 数组，已由 LCD_Driver.c 包含 |
| [FreeRTOS](FreeRTOS) 和 [FreeRTOSConfig.h](FreeRTOSConfig.h) | 内核、移植层、heap_4 和配置示例 |
| [LCD_ImageConverter.exe](LCD_ImageConverter.exe) | Windows 图片取模工具 |

1. 将 `Device` 下的三个 `.c` 文件加入编译，加入 `Device` 头文件搜索路径。保留同目录的头文件。
2. 已有 FreeRTOS 的工程可复用现有内核，补齐 [FreeRTOS_IncAll.h](FreeRTOS/Inc/FreeRTOS_IncAll.h) 依赖。避免重复编译内核、移植层或多套堆管理实现。
3. 使用仓库自带内核时，将 `FreeRTOS/Src` 中的源文件加入工程，添加仓库根目录和 `FreeRTOS/Inc` 到头文件搜索路径。配置示例使用 60 MHz 内核时钟、100 Hz 系统节拍和 10 KiB 堆。按实际时钟调整 `configCPU_CLOCK_HZ`。
4. 将 SVC、PendSV、SysTick 分别接到 `vPortSVCHandler`、`xPortPendSVHandler`、`xPortSysTickHandler`。若 SysTick 交给 FreeRTOS，可让 HAL 使用单独的定时器作为时基。

## 2. 配置引脚和 DMA

以下为参考板接线。控制脚的宏由接入工程的 `main.h` 提供。换引脚时同步调整对应的 `_Pin` 和 `_GPIO_Port`。

| LCD 信号 | STM32F103RC | 配置或宏前缀 |
| --- | --- | --- |
| SCK | PB3 | SPI3_SCK，复用推挽 |
| MOSI / SDA | PB5 | SPI3_MOSI，复用推挽 |
| CS / NSS | PD2 | `LCD_NSS`，低电平选中 |
| D/C / RS | PC12 | `LCD_RS`，低电平命令，高电平数据 |
| RST | PB4 | `LCD_RST`，低电平复位 |
| 背光控制 | PB6 | `LCD_Backboard`，参考板高电平点亮 |

例如 PD2 对应 `LCD_NSS_Pin` 和 `LCD_NSS_GPIO_Port`。使用 PB3、PB4 时选择 SWD 调试，释放 JTAG 引脚。

- **SPI3** 使用全局句柄 `hspi3`，主机单线发送、8 位、MSB 先发、软件片选、模式 0（CPOL = 0，CPHA = 0）。参考配置的 APB1 时钟为 30 MHz，二分频后 SCK 为 15 MHz。
- **发送 DMA** 使用 DMA2 通道 2，内存到外设、内存地址递增、外设地址固定、两端均按字节传输、普通模式。将 DMA 句柄关联到 `hspi3.hdmatx`。
- **中断** 在 DMA2 通道 2 中断中调用 `HAL_DMA_IRQHandler(&hdma_spi3_tx)`，在 SPI3 中断中调用 `HAL_SPI_IRQHandler(&hspi3)`。参考配置的中断抢占优先级为 6，符合随附配置的 FreeRTOS 中断调用限制。已有 `HAL_SPI_TxCpltCallback` 时合并逻辑，只保留一个定义。

## 3. 第一次点亮

完成外设配置后，将以下包装任务放在应用层。首次编译前，请按文末的[程序纠错](#程序纠错)检查代码。

```c
#include "LCD_Driver.h"
#include "task.h"

static void DisplayTask(void *arg)
{
    LCD_Task(arg);       /* 初始化屏幕，在 (0, 40) 显示示例图 */
    vTaskDelete(NULL);
}
```

在 `main()` 中完成系统时钟、GPIO、DMA 和 SPI3 初始化后创建任务。已有调度器启动代码时只需加入任务创建部分。

```c
if (xTaskCreate(DisplayTask, "LCD", 256, NULL,
                tskIDLE_PRIORITY + 2, NULL) != pdPASS)
{
    Error_Handler();
}
vTaskStartScheduler();
```

这里的 256 是栈元素数，在 Cortex-M3 上为 1 KiB。使用浮点格式化时请测量任务剩余栈空间。初始化依赖 `vTaskDelay` 和 DMA 完成信号量，应在任务上下文中执行一次。

## 4. 自定义显示内容

想先测试文字和数字时，可用下面的代码替换包装任务中的 `LCD_Task(arg);`，保留末尾的 `vTaskDelete(NULL);`。

```c
if (LCD_DriverInit() != 0)
{
    Error_Handler();
}

LCD_ClearArea(0, 0, 240, 320, 0xFFFF);  /* 白色背景 */
LCD_ClearArea(0, 0, 240, 4, 0x07E0);    /* 绿色横条 */
LCD_ShowStr(8, 12, "ST7789P3");
LCD_ShowHexNum(8, 36, 0xAB, 4);         /* 00AB */
LCD_ShowDecNum(8, 60, -42, 4);          /* -0042 */
LCD_ShowFloatNum(8, 84, 3.14159f, 4);   /* 3.142 */
```

坐标原点在左上角，横向范围 0～239，纵向范围 0～319。以下接口成功返回 `0`，检测到失败时返回 `-1`。

| 接口 | 使用要点 |
| --- | --- |
| `LCD_DriverInit()` | 初始化、刷白屏、打开背光 |
| `LCD_ClearArea(x, y, w, h, color)` | 用 RGB565 填充矩形，宽高按像素数计算 |
| `LCD_ShowStr(x, y, str)` | 单行 ASCII，每个字符占 8×16 像素，不自动换行，字库外显示问号 |
| `LCD_ShowHexNum(x, y, num, length)` | 无符号整数，大写十六进制，最少 1～8 位，左补零 |
| `LCD_ShowDecNum(x, y, num, length)` | 有符号整数，最少 1～10 位，负号另计，超出指定位数仍完整显示 |
| `LCD_ShowFloatNum(x, y, num, digits)` | 保留 1～7 位有效数字，必要时使用科学计数法 |
| `LCD_ShowImage(x, y, w, h, image)` | 传入完整数组，尺寸须与图片头一致，整幅图必须在屏幕内 |

## 5. 换成自己的图片

1. 在 Windows 打开取模工具，拖入 PNG、JPG、BMP 或 GIF。大图等比缩小到 240×320 以内，透明区域合成白色背景。
2. 选择 RGB565 彩色或 1 位黑白点阵。黑白模式可调整阈值。将数组名设为 `img_logo`，导出为 `img_logo.h`。
3. 在使用图片的单个 `.c` 文件顶部包含 `#include "img_logo.h"`，在屏幕初始化后调用下方接口。

```c
LCD_ShowImage(0, 0, img_logo_WIDTH, img_logo_HEIGHT, img_logo);
```

图片头共 5 字节，依次为位深、宽度和高度，宽高各占两字节，高字节在前。保留工具生成的 `static const` 和全部数据。RGB565 按高字节先发，黑白图每字节存 8 个像素，最高位在左，每行独立补齐到整字节。

| 240×240 图片 | 含图片头的数组大小 |
| --- | ---: |
| RGB565 彩图 | 115,205 字节 |
| 黑白点阵 | 7,205 字节 |

## 排查显示问题

- **DMA 发送超时** — 检查中断是否进入 HAL 回调，确认 SPI3 分支释放了正确的信号量。发送前应先完成初始化。
- **图片不显示** — 检查函数返回值。240 像素宽的图片只能从 `x = 0` 开始。直接传入 PNG 文件字节或跳过 5 字节图片头都会导致解析失败。
- **多任务绘制错位** — 驱动共用静态行缓冲区和 SPI3。可让一个任务统一绘制，或用互斥锁保护整个绘制调用。DMA 完成信号量只负责通知传输完成。

## 许可说明

FreeRTOS 内核文件保留了原作者的版权声明与 MIT 许可文本，详见 [FreeRTOS.h](FreeRTOS/Inc/FreeRTOS.h)。

## 程序纠错

### SPI 指针传参

> [!IMPORTANT]
> **先在接入工程中修正两处指针传参。** 当前版本的 [SPI_Device.c](Device/SPI_Device.c) 在 Arm Compiler 6.24 下会报两处类型错误。下表给出需要替换的完整语句。

| 位置 | 在接入工程中使用的写法 | 原因 |
| --- | --- | --- |
| [第 79 行](Device/SPI_Device.c#L79) | `xSemaphoreGiveFromISR(Data->tx_sem, &xHigher);` | FreeRTOS 通过指针写回是否需要切换任务 |
| [第 87 行](Device/SPI_Device.c#L87) | `.hspi = &hspi3` | 私有数据的 `hspi` 成员保存 HAL 句柄地址 |

### FreeRTOS 任务返回

[示例函数 LCD_Task](Device/LCD_Driver.c) 显示图片后会返回。FreeRTOS 任务入口不能直接返回。第 3 节的 `DisplayTask` 包装了示例函数，并在绘制后删除当前任务。LCD 会保留画面。
