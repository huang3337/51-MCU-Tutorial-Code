#ifndef _headfile_h
#define _headfile_h

typedef unsigned char uint8_t;
typedef unsigned int  uint16_t;
typedef unsigned long uint32_t;

#include <STC89C5xRC.H>
#include <intrins.h>

#include "Delay.h"
#include "lcd12864.h"
#include "MatrixKey.h"
#include "Key.h"
#include "Timer0.h"
#include "game.h"

/*
 * 板级功能开关（引脚以原理图与实际接线为准）
 * BUZZER_ENABLE=1：蜂鸣器启用（P2^5 与 LCD12864_WR 同脚，鸣响期间避免写 LCD）。
 * BUZZER_ENABLE=0：蜂鸣器静音禁用（接口仍可调用，但不会翻转 P2^5，且保持该脚为高电平以释放给 LCD）。
 * USE_24C02_EEPROM=1：高分写入 AT24C02；=0：高分仅保存在 RAM，掉电丢失。
 */
#ifndef BUZZER_ENABLE
#define BUZZER_ENABLE       1
#endif
#ifndef USE_24C02_EEPROM
#define USE_24C02_EEPROM    1
#endif

#endif
