#include "headfile.h"


/**
  * @brief  获取独立按键键码
  * @param  无
  * @retval 按下按键的键码，范围：0~2，无按键按下时返回值为0
  *         1=确认键(P3.1), 2=取消键(P3.0)
  */
unsigned char Key()
{
	unsigned char KeyNumber = 0;
	
	if(P31 == 0){Delay(20);while(P31 == 0);Delay(20);KeyNumber = 1;} // 确认键
	if(P30 == 0){Delay(20);while(P30 == 0);Delay(20);KeyNumber = 2;} // 取消键
	
	return KeyNumber;
}
