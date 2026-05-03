#ifndef _lcd12864_H
#define _lcd12864_H

#include "headfile.h"

// LCD12864 控制/选择脚
sbit LCD12864_RS=P2^6; // 0:命令 1:数据
sbit LCD12864_WR=P2^5; // 写使能
sbit LCD12864_E=P2^7;  // 使能锁存

// LCD12864 数据端口/并口模式选择
#define LCD12864_DATAPORT	P0	// LCD12864 数据总线
sbit LCD12864_PSB=P3^2; // 8位/4位并口选择

// LCD12864 功能接口
void lcd12864_init(void);
void lcd12864_clear(void);
void lcd12864_show_string(uint8_t x,uint8_t y,uint8_t *str);
#endif