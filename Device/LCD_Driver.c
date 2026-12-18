#include "LCD_Driver.h"
#include "img_download.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

extern struct LCD_Device stm32_lcd_device;

/* 作用：将显示接口绑定到默认 LCD 设备 */
static pD_LCD LCD = &stm32_lcd_device;

#define LCD_WIDTH       240U  /* 竖屏的像素宽度 */
#define LCD_HEIGHT      320U  /* 竖屏的像素高度 */
#define LCD_TEXT_COLOR  0x0000U  /* 文字和单色图的前景色，RGB565 黑色 */
#define LCD_BG_COLOR    0xFFFFU  /* 文字和单色图的背景色，RGB565 白色 */

/*
作用：设置包含两个端点的写入窗口，准备接收像素
参数1：x0，起始列
参数2：y0，起始行
参数3：x1，结束列
参数4：y1，结束行
返回值：成功返回 0，参数无效、越界或发送失败返回 -1
*/
static int8_t LCD_SetWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    static uint8_t addr[4];  /* 起点和终点各占两个字节，高字节先发 */

    if (x0 > x1 || y0 > y1 || x1 >= LCD_WIDTH || y1 >= LCD_HEIGHT)
        return SPI_iERR;

    /* 0x2A 设置列范围，发送 x0 和 x1。 */
    addr[0] = (uint8_t)(x0 >> 8);
    addr[1] = (uint8_t)x0;
    addr[2] = (uint8_t)(x1 >> 8);
    addr[3] = (uint8_t)x1;
    if (LCD->SendCommand(LCD, 0x2A) != SPI_OK)
        return SPI_iERR;
    if (LCD->SendDatas(LCD, addr, sizeof(addr)) != SPI_OK)
        return SPI_iERR;

    /* 0x2B 设置行范围，发送 y0 和 y1。 */
    addr[0] = (uint8_t)(y0 >> 8);
    addr[1] = (uint8_t)y0;
    addr[2] = (uint8_t)(y1 >> 8);
    addr[3] = (uint8_t)y1;
    if (LCD->SendCommand(LCD, 0x2B) != SPI_OK)
        return SPI_iERR;
    if (LCD->SendDatas(LCD, addr, sizeof(addr)) != SPI_OK)
        return SPI_iERR;

    /* 0x2C 之后发送的像素从窗口左上角开始写入。 */
    return LCD->SendCommand(LCD, 0x2C);
}

/* 作用：为清屏和图片显示共用一行 RGB565 像素缓冲区 */
static uint8_t lcdRow[LCD_WIDTH * 2U];

/*
作用：检查矩形范围并按宽高设置写入窗口
参数1：x，左上角横坐标（像素）
参数2：y，左上角纵坐标（像素）
参数3：width，区域宽度（像素）
参数4：height，区域高度（像素）
返回值：成功返回 0，参数无效、越界或发送失败返回 -1
*/
static int8_t LCD_OpenArea(uint16_t x, uint16_t y, uint16_t width, uint16_t height)
{
    if (width == 0U || height == 0U || x >= LCD_WIDTH || y >= LCD_HEIGHT)
        return SPI_iERR;
    if (width > LCD_WIDTH - x || height > LCD_HEIGHT - y)
        return SPI_iERR;

    return LCD_SetWindow(x, y, x + width - 1U, y + height - 1U);
}

/*
作用：用指定颜色填充矩形区域
参数1：x，左上角横坐标（像素）
参数2：y，左上角纵坐标（像素）
参数3：width，区域宽度（像素）
参数4：height，区域高度（像素）
参数5：color，RGB565 颜色值，0xFFFF 为白色，0x0000 为黑色
返回值：成功返回 0，参数无效、越界或发送失败返回 -1
*/
int8_t LCD_ClearArea(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t color)
{
    if (LCD_OpenArea(x, y, width, height) != SPI_OK)
        return SPI_iERR;

    for (uint16_t col = 0; col < width; col++)
    {
        lcdRow[2U * col] = (uint8_t)(color >> 8);
        lcdRow[2U * col + 1U] = (uint8_t)color;
    }

    for (uint16_t row = 0; row < height; row++)
    {
        if (LCD->SendDatas(LCD, lcdRow, width * 2U) != SPI_OK)
            return SPI_iERR;
    }
    return SPI_OK;
}

#define LCD_IMAGE_RGB565  16U  /* 彩色图片每像素占 16 位 */
#define LCD_IMAGE_MONO     1U  /* 单色图片每像素占 1 位 */
#define LCD_IMAGE_HEADER   5U  /* 图片头字节数，包含位深、宽度和高度 */

/*
作用：逐行显示 RGB565 彩图或单色点阵
参数1：x，左上角横坐标（像素）
参数2：y，左上角纵坐标（像素）
参数3：width，图片宽度（像素）
参数4：height，图片高度（像素）
参数5：image，包含 5 字节格式和尺寸信息的完整图片数组
返回值：成功返回 0，参数无效、越界或发送失败返回 -1
*/
int8_t LCD_ShowImage(uint16_t x, uint16_t y, uint16_t width, uint16_t height, const uint8_t *image)
{
    if (image == NULL)
        return SPI_iERR;

    uint8_t format = image[0];  /* 读取每个像素占用的位数 */
    if (format != LCD_IMAGE_RGB565 && format != LCD_IMAGE_MONO)
        return SPI_iERR;
    if (width != ((image[1] << 8) | image[2]) || height != ((image[3] << 8) | image[4]))
        return SPI_iERR;
    if (LCD_OpenArea(x, y, width, height) != SPI_OK)
        return SPI_iERR;

    const uint8_t *pixels = image + LCD_IMAGE_HEADER;  /* 跳过图片头，指向首行像素 */
    for (uint16_t row = 0; row < height; row++)
    {
        if (format == LCD_IMAGE_RGB565)
        {
            memcpy(lcdRow, pixels, width * 2U);
            pixels += width * 2U;
        }
        else
        {
            /* 每字节存 8 个点，bit7 在左，1 为黑色，0 为白色。 */
            for (uint16_t col = 0; col < width; col++)
            {
                uint8_t bit = pixels[col / 8U] & (0x80U >> (col % 8U));  /* 取出当前点对应的位 */
                uint16_t color = bit ? LCD_TEXT_COLOR : LCD_BG_COLOR;  /* 将单色点转换为 RGB565 颜色 */
                lcdRow[2U * col] = (uint8_t)(color >> 8);
                lcdRow[2U * col + 1U] = (uint8_t)color;
            }
            pixels += (width + 7U) / 8U;  /* 每行末尾不足 8 位也占一个字节 */
        }
        if (LCD->SendDatas(LCD, lcdRow, width * 2U) != SPI_OK)
            return SPI_iERR;
    }
    return SPI_OK;
}

/*
作用：绘制一个 8×16 的 ASCII 字符
参数1：x，左上角横坐标（像素）
参数2：y，左上角纵坐标（像素）
参数3：ch，字符编码，超出字库范围时显示问号
返回值：成功返回 0，参数无效、越界或发送失败返回 -1
*/
static int8_t LCD_ShowChar(uint16_t x, uint16_t y, uint8_t ch)
{
    /* 单个 LCD 任务复用 256 字节像素缓冲区，避免占用任务栈。 */
    static uint8_t pixels[LCD_FONT_WIDTH * LCD_FONT_HEIGHT * 2U];
    uint16_t index = 0U;  /* 下一个待填充的字节位置 */

    if (x > LCD_WIDTH - LCD_FONT_WIDTH || y > LCD_HEIGHT - LCD_FONT_HEIGHT)
        return SPI_iERR;

    const uint8_t *glyph = LCD_FontGetGlyph(ch);  /* 每个字节表示一行 */
    for (uint8_t row = 0U; row < LCD_FONT_HEIGHT; row++)
    {
        for (uint8_t col = 0U; col < LCD_FONT_WIDTH; col++)
        {
            /* 从 bit7 到 bit0 依次取出从左到右的 8 个点。 */
            uint16_t color = (glyph[row] & (0x80U >> col)) ? LCD_TEXT_COLOR : LCD_BG_COLOR;  /* 按字模选用文字色或背景色 */
            pixels[index++] = (uint8_t)(color >> 8);
            pixels[index++] = (uint8_t)color;
        }
    }

    /* 终点也占一个像素，所以右下角是 (x + 7, y + 15)。 */
    if (LCD_SetWindow(x, y, x + LCD_FONT_WIDTH - 1U, y + LCD_FONT_HEIGHT - 1U) != SPI_OK)
        return SPI_iERR;

    return LCD->SendDatas(LCD, pixels, sizeof(pixels));
}

/*
作用：调用默认 LCD 设备的初始化接口
参数：无
返回值：成功返回 0，检测到发送失败时返回 -1
*/
int8_t LCD_DriverInit(void)
{
    return LCD->Init(LCD);
}

/*
作用：从指定位置向右逐个绘制 ASCII 字符
参数1：x，左上角横坐标（像素）
参数2：y，左上角纵坐标（像素）
参数3：str，以 '\0' 结尾的字符串
返回值：成功返回 0，参数无效、越界或发送失败返回 -1
*/
int8_t LCD_ShowStr(uint16_t x, uint16_t y, const char *str)
{
    if (str == NULL)
        return -1;

    for (uint16_t i = 0; str[i] != '\0'; i++)
    {
        if (LCD_ShowChar(x, y, str[i]) != SPI_OK)
            return -1;
        x += LCD_FONT_WIDTH;
    }
    return 0;
}

/*
作用：显示大写十六进制数，省略 0x 前缀
参数1：x，左上角横坐标（像素）
参数2：y，左上角纵坐标（像素）
参数3：num，待显示的无符号整数
参数4：length，最少位数（1～8），不足补 0，超出不截断
返回值：成功返回 0，参数无效、越界或发送失败返回 -1
*/
int8_t LCD_ShowHexNum(uint16_t x, uint16_t y, uint32_t num, uint8_t length)
{
    static const char hex[] = "0123456789ABCDEF";  /* 将 0～15 映射到十六进制字符 */
    char text[9] = {0};  /* 最多 8 位数字，最后一字节保留给 '\0' */
    uint8_t pos = 8;  /* 从结束符前一位开始写入十六进制数字 */

    if (length < 1U || length > 8U)
        return -1;

    /* 从右向左填，每次取最低 4 位。数字用完后继续取就能补 0。 */
    while (num != 0U || 8U - pos < length)
    {
        pos--;
        text[pos] = hex[num & 0x0FU];
        num >>= 4;
    }
    return LCD_ShowStr(x, y, &text[pos]);
}

/*
作用：显示带符号的十进制整数
参数1：x，左上角横坐标（像素）
参数2：y，左上角纵坐标（像素）
参数3：num，待显示的整数
参数4：length，最少数字位数（1～10），不足补 0，负号另计
返回值：成功返回 0，参数无效、越界或发送失败返回 -1
*/
int8_t LCD_ShowDecNum(uint16_t x, uint16_t y, int32_t num, uint8_t length)
{
    char text[12] = {0};  /* 负号、10 位数字和 '\0' */
    uint8_t pos = 11;  /* 从结束符前一位开始写入十进制数字 */
    uint32_t value;

    if (length < 1U || length > 10U)
        return -1;

    /* 先扩展到 64 位，避免对 -2147483648 直接取负时溢出。 */
    if (num < 0)
        value = (uint32_t)(-(int64_t)num);
    else
        value = (uint32_t)num;

    /* 取余得到个位，除以 10 去掉个位。 */
    while (value != 0U || 11U - pos < length)
    {
        pos--;
        text[pos] = (char)('0' + value % 10U);
        value /= 10U;
    }
    if (num < 0)
    {
        pos--;
        text[pos] = '-';
    }
    return LCD_ShowStr(x, y, &text[pos]);
}

/*
作用：按有效数字位数显示浮点数，必要时使用科学计数法
参数1：x，左上角横坐标（像素）
参数2：y，左上角纵坐标（像素）
参数3：num，待显示的有限浮点数
参数4：significantDigits，有效数字位数（1～7）
返回值：成功返回 0，参数无效、格式化失败、越界或发送失败返回 -1
*/
int8_t LCD_ShowFloatNum(uint16_t x, uint16_t y, float num, uint8_t significantDigits)
{
    char text[24];  /* 为符号、小数点、指数和字符串结束符留出空间 */
    int len;

    if (significantDigits < 1U || significantDigits > 7U || !isfinite(num))
        return -1;

    /* %g 按有效数字舍入，# 保留末尾的 0，例如 1.2 显示为 1.200。 */
    if (significantDigits == 1U)
        len = snprintf(text, sizeof(text), "%.1g", (double)num);
    else
        len = snprintf(text, sizeof(text), "%#.*g", significantDigits, (double)num);

    if (len <= 0 || (size_t)len >= sizeof(text))
        return -1;

    /* 整数部分刚好占满有效位时，去掉 # 留下的小数点。 */
    if (text[len - 1] == '.')
        text[len - 1] = '\0';
    return LCD_ShowStr(x, y, text);
}

/*
作用：初始化屏幕，依次显示数字、字符串和图片后进入空循环
参数1：pvParamaters，任务参数，当前未使用
返回值：无
*/
void LCD_Task(void *pvParamaters)
{
	LCD_DriverInit();
	LCD_ShowImage(0, 40, img_download_WIDTH, img_download_HEIGHT, img_download);
}
