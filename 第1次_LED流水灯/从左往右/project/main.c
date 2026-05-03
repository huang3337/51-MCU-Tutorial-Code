#include <REGX52.H>
#include <intrins.h>

void Delay(unsigned int xms)		//@11.0592MHz
{
	unsigned int z;
	for(z = 0; z < xms; z++)
	{
		unsigned char i, j;

		_nop_();
		i = 2;
		j = 199;
		do
		{
		  while (--j);
		} while (--i);
	}
}


void main(void)
{
	unsigned char i;
	while(1)
	{
		for(i = 0;i < 8;i++)
		{
			P2 = ~(0x01 << i);
			Delay(300);
		}
	}
}

