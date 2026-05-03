/**
 * @file    buzzer.c
 * @brief   无源蜂鸣器；BUZZER_ENABLE 见 headfile.h
 */
#include "headfile.h"
#include "buzzer.h"

// P2^5：空闲=1；s_buzzer_ms_left 由 ISR 递减，主程序用 IsBusy/WaitDone 读，须 volatile
// 为了让 buzzer 模块始终是“同一套 API”，这里不再用 #if 裁剪实现；
// 当 BUZZER_ENABLE=0 时，所有接口保持安全空操作（且不翻转 IO）。
sbit s_buzz_io = P2^5;
static volatile unsigned int s_buzzer_ms_left;
static const unsigned char s_buzzer_enabled = (unsigned char)(BUZZER_ENABLE ? 1u : 0u);

void Buzzer_Init(void)
{
    s_buzz_io = 1;              // 关蜂鸣：引脚固定为高，与 LCD 写空闲态一致
    s_buzzer_ms_left = 0;
}

void Buzzer_Request(unsigned int duration_ms)
{
    if (!s_buzzer_enabled) {
        s_buzz_io = 1;
        s_buzzer_ms_left = 0;
        return;
    }
    if (duration_ms > 3000u) { //单次最长 3s，防参数过大占死同脚 LCD
        duration_ms = 3000u;
    }
    s_buzzer_ms_left = duration_ms; //剩余毫秒数：ISR 每 1ms 减 1，减到 0 停
}

void Buzzer_Timer1MsHook(void)
{
    if (!s_buzzer_enabled) {
        s_buzz_io = 1;
        s_buzzer_ms_left = 0;
        return;
    }
    if (s_buzzer_ms_left == 0u) {
        return;                 //未在播放，不占 CPU 翻转
    }
    s_buzz_io = (unsigned char)!s_buzz_io; //方波驱动无源蜂鸣器
    s_buzzer_ms_left--;         //与 Timer0 周期对齐的“软定时”
    if (s_buzzer_ms_left == 0u) {
        s_buzz_io = 1;          //播完拉回高，释放 P2^5 给 LCD 作 WR
    }
}

unsigned char Buzzer_IsBusy(void)
{
    if (!s_buzzer_enabled) {
        return 0u;
    }
    //非 0 表示仍在倒计时，主程序可轮询；与 ISR 写同一变量故用 volatile
    return (unsigned char)(s_buzzer_ms_left != 0u);
}

void Buzzer_WaitDone(void)
{
    if (!s_buzzer_enabled) {
        return;
    }
    //空转等待：须保持 EA=1，否则 ISR 不跑、计数不减会死等
    while (Buzzer_IsBusy()) {
    }
}
