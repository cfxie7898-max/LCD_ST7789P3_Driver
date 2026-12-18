#ifndef LCD_DRIVER_H
#define LCD_DRIVER_H  /* 防止重复包含 LCD_Driver.h */

#include <stdint.h>
#include <string.h>
#include "LCD_Device.h"
#include "LCD_Font.h"

/*
作用：调用默认 LCD 设备的初始化接口
参数：无
返回值：成功返回 0，检测到发送失败时返回 -1
*/
int8_t LCD_DriverInit(void);

/*
作用：用指定颜色填充矩形区域
参数1：x，左上角横坐标（像素）
参数2：y，左上角纵坐标（像素）
参数3：width，区域宽度（像素）
参数4：height，区域高度（像素）
参数5：color，RGB565 颜色值，0xFFFF 为白色，0x0000 为黑色
返回值：成功返回 0，参数无效、越界或发送失败返回 -1
*/
int8_t LCD_ClearArea(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t color);

/*
作用：逐行显示 RGB565 彩图或单色点阵
参数1：x，左上角横坐标（像素）
参数2：y，左上角纵坐标（像素）
参数3：width，图片宽度（像素）
参数4：height，图片高度（像素）
参数5：image，包含 5 字节格式和尺寸信息的完整图片数组
返回值：成功返回 0，参数无效、越界或发送失败返回 -1
*/
int8_t LCD_ShowImage(uint16_t x, uint16_t y, uint16_t width, uint16_t height, const uint8_t *image);

/*
作用：从指定位置向右逐个绘制 ASCII 字符
参数1：x，左上角横坐标（像素）
参数2：y，左上角纵坐标（像素）
参数3：str，以 '\0' 结尾的字符串
返回值：成功返回 0，参数无效、越界或发送失败返回 -1
*/
int8_t LCD_ShowStr(uint16_t x, uint16_t y, const char *str);

/*
作用：显示大写十六进制数，省略 0x 前缀
参数1：x，左上角横坐标（像素）
参数2：y，左上角纵坐标（像素）
参数3：num，待显示的无符号整数
参数4：length，最少位数（1～8），不足补 0，超出不截断
返回值：成功返回 0，参数无效、越界或发送失败返回 -1
*/
int8_t LCD_ShowHexNum(uint16_t x, uint16_t y, uint32_t num, uint8_t length);

/*
作用：显示带符号的十进制整数
参数1：x，左上角横坐标（像素）
参数2：y，左上角纵坐标（像素）
参数3：num，待显示的整数
参数4：length，最少数字位数（1～10），不足补 0，负号另计
返回值：成功返回 0，参数无效、越界或发送失败返回 -1
*/
int8_t LCD_ShowDecNum(uint16_t x, uint16_t y, int32_t num, uint8_t length);

/*
作用：按有效数字位数显示浮点数，必要时使用科学计数法
参数1：x，左上角横坐标（像素）
参数2：y，左上角纵坐标（像素）
参数3：num，待显示的有限浮点数
参数4：significantDigits，有效数字位数（1～7）
返回值：成功返回 0，参数无效、格式化失败、越界或发送失败返回 -1
*/
int8_t LCD_ShowFloatNum(uint16_t x, uint16_t y, float num, uint8_t significantDigits);

/*
作用：初始化屏幕，依次显示数字、字符串和图片后进入空循环
参数1：pvParamaters，任务参数，当前未使用
返回值：无
*/
void LCD_Task(void *pvParamaters);

#endif
