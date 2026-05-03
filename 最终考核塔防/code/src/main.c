
#include "headfile.h"

void main(void)
{
    uint8_t mk = 0;   //矩阵键值
    uint8_t ik = 0;   //独立键值
    
    //硬件初始化
    lcd12864_init();
    Timer0_Init();
    
    //游戏初始化
    Game_Init();
    
    //主循环
    while(1)
    {
        //扫描按键输入
        mk = MatrixKey();
        ik = Key();
        
        //处理输入(有键按下时)
        if(mk != 0 || ik != 0)
        {
            Game_HandleInput(mk, ik);
        }
        
        //游戏逻辑更新(由100ms定时器驱动)
        Game_Update();
    }
}
