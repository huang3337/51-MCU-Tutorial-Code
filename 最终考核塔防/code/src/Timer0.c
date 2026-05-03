#include "headfile.h"
#include "buzzer.h"

static uint8_t tick_count = 0;

/**
  * @brief  定时器0初始化，1毫秒@11.0592MHz
  * @param  无
  * @retval 无
  */
void Timer0_Init(void)		//1毫秒@11.0592MHz
{
	TMOD &= 0xF0;			//设置定时器模式
	TMOD |= 0x01;			//设置定时器模式
	TL0 = 0x66;				//设置定时初始值
	TH0 = 0xFC;				//设置定时初始值
	TF0 = 0;				//清除TF0标志
	TR0 = 1;				//定时器0开始计时
	ET0 = 1;
	EA = 1;
	PT0 = 0;
}

/**
  * @brief  定时器0中断服务函数
  * @note   每1ms进入一次, 每100ms设置游戏tick标志
  */
void Timer0_Isr(void) interrupt 1
{
	TL0 = 0x66;				//重装定时初始值
	TH0 = 0xFC;				//重装定时初始值
	
	tick_count++;
	if(tick_count >= GAME_TICK_MS) {
		tick_count = 0;
		g_tick_flag = 1;
	}
	Buzzer_Timer1MsHook();
}

