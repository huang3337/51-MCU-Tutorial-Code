#include <REGX52.H>
#include "Delay.h"
#include "Nixie.h"

unsigned char Display_Buf[4] = {22,22,22,22};

unsigned char NixieTable[]={ 
 
                0x3F,  //"0"
                0x06,  //"1"
                0x5B,  //"2"
                0x4F,  //"3"
                0x66,  //"4"
                0x6D,  //"5"
                0x7D,  //"6"
                0x07,  //"7"
                0x7F,  //"8"
                0x6F,  //"9"
                0x77,  //"A"
                0x7C,  //"B"
                0x39,  //"C"
                0x5E,  //"D"
                0x79,  //"E"
                0x71,  //"F"
                0x76,  //"H"
                0x38,  //"L"
                0x37,  //"n"
                0x3E,  //"u"
                0x73,  //"P"
                0x5C,  //"o"
                0x40,  //"-"
                0x00,  //熄灭
                0x50  //r
 
                         };

						 


						 
//数码管刷新函数，在主循环中不断刷新						 
void Nixie()
{
	unsigned char i;
	for(i=0;i<4;i++)
	{
		switch(i)
		{
			case 0:P2_4=1;P2_3=1;P2_2=1;break;
			case 1:P2_4=1;P2_3=1;P2_2=0;break;
			case 2:P2_4=1;P2_3=0;P2_2=1;break;
			case 3:P2_4=1;P2_3=0;P2_2=0;break;
			case 4:P2_4=0;P2_3=1;P2_2=1;break;
			case 5:P2_4=0;P2_3=1;P2_2=0;break;
			case 6:P2_4=0;P2_3=0;P2_2=1;break;
			case 7:P2_4=0;P2_3=0;P2_2=0;break;
		}
	P0=NixieTable[Display_Buf[i]];
	Delay(1);				//显示一段时间
	P0=0x00;				//段码清0，消影
	}

}


//mode=0（显示数字）、mode=1（成功）、mode=2（失败）
void Show_SetState(unsigned char mode, unsigned char* nums)
{
	if(mode == 0)
	{	
		unsigned char i;
		for(i=0;i<4;i++)
		Display_Buf[i] = nums[i];
	}
	else if(mode == 1)//显示PA55
	{
		Display_Buf[0]=20;
		Display_Buf[1]=10;
		Display_Buf[2]=5;
		Display_Buf[3]=5;
	}
	else if(mode == 2)//显示Err
	{
		Display_Buf[0]=14;
		Display_Buf[1]=24;
		Display_Buf[2]=24;
		Display_Buf[3]=23;
	}
}