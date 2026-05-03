/**
 * @file    buzzer.h
 * @brief   无源蜂鸣器：P2^5 与 LCD12864_WR 同脚，IsBusy/WaitDone 供发声结束后再写 LCD。
 */
#ifndef __BUZZER_H__
#define __BUZZER_H__

void Buzzer_Init(void);                    /* 静音，计数清零 */
void Buzzer_Request(unsigned int duration_ms); /* 按毫秒启动发声（非阻塞） */
void Buzzer_Timer1MsHook(void);            /* 每 1ms：Timer0 ISR 末尾调用 */
unsigned char Buzzer_IsBusy(void);       /* 1=仍在响，0=已停（可安全写 LCD） */
void Buzzer_WaitDone(void);              /* 忙等到发声结束；勿关总中断 */

#endif
