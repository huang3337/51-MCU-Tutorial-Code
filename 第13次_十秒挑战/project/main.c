#include <REGX52.H>
#include <stdio.h>
#include "Delay.h"
#include "Key.h"
#include "Nixie.h"
#include "Timer0.h"
#include "UART.h"
#include "MatrixLED.h" 

// ================= 字库 (存入 ROM，防止内存溢出) =================
unsigned char code Font_S[] = {0x00, 0x64, 0x92, 0x92, 0x92, 0x4C, 0x00, 0x00}; // S
unsigned char code Font_A[] = {0x00, 0x3E, 0x48, 0x88, 0x88, 0x48, 0x3E, 0x00}; // A
unsigned char code Font_F[] = {0x00, 0xFE, 0x90, 0x90, 0x90, 0x80, 0x00, 0x00}; // F

// ================= 全局变量 =================
volatile unsigned char Min = 0;      
volatile unsigned char Sec = 0;      
volatile unsigned char MiniSec = 0;  

volatile bit IsRunning = 0;          
volatile bit IsFinished = 0;         

volatile unsigned int UI_ToggleTimer = 0; 
volatile bit ShowMatrix = 0;              
unsigned char RankIndex = 0;              // 0:无, 1:'S', 2:'A', 3:'F'

void Check_Result(void);
void Display_Loop(void);

void main()
{
    unsigned char KeyNum = 0;
    
    Timer0_Init(); 
    UART_Init();   
    MatrixLED_Init(); 
    
    ES = 0; // 关闭串口中断，否则会导致程序在定时器卡死，因为模块中开了串口中断，但串口中段函数（interrupt 4）没用上
    
    UART_SendString("==== 10-Second Challenge ====\r\n");

    while(1)
    {
        KeyNum = Key();
        
        if(KeyNum == 1) // K1键：启动 / 暂停
        {
            if(IsRunning == 0) 
            {
                if(IsFinished == 0) 
                {
                    IsRunning = 1;  
                    RankIndex = 0;  
                    ShowMatrix = 0; // 强制进入时间显示
                }
            }
            else // 暂停
            {
                IsRunning = 0;      
                IsFinished = 1;     
                Check_Result();     
            }
        }
        else if(KeyNum == 2) // K2键：清零复位
        {
            if(IsRunning == 0) 
            {
                Min = 0; Sec = 0; MiniSec = 0;        
                IsFinished = 0; 
                RankIndex = 0;
                ShowMatrix = 0; 
                UART_SendString("System Reset.\r\n");
            }
        }

        // 持续刷新显示器
        Display_Loop();
    }
}

// ================= 定时器0中断 =================
void Timer0_Routine() interrupt 1
{
    static unsigned int T0Count = 0;
    TL0 = 0x66; TH0 = 0xFC; // 1ms
    
    T0Count++;
    if(T0Count >= 10) 
    {
        T0Count = 0;
        if(IsRunning) 
        {
            MiniSec++;
            if(MiniSec >= 100) 
            {
                MiniSec = 0;
                Sec++;
                if(Sec >= 60) 
                {
                    Sec = 0; Min++;
                    if(Min >= 60) Min = 0; 
                }
            }
        }
    }
    
    // --- 动画切换逻辑 ---
    if(IsFinished)
    {
        UI_ToggleTimer++;
        if(UI_ToggleTimer >= 2000) // 2秒切屏
        {
            UI_ToggleTimer = 0;
            ShowMatrix = !ShowMatrix; 
        }
    }
    else
    {
        UI_ToggleTimer = 0;
        ShowMatrix = 0; 
    }
}

// ================= 智能双屏显示 =================
void Display_Loop(void)
{
    //状态标志位，确保状态切换时只执行一次清理动作
    static bit MatrixCleared = 0; 

    if(ShowMatrix && RankIndex != 0)
    {
        // ----------------- 【模式1：点阵屏显示】 -----------------
        unsigned char i;
        unsigned char code *font;
        MatrixCleared = 0; // 标记点阵屏正在使用

        if(RankIndex == 1) font = Font_S;
        else if(RankIndex == 2) font = Font_A;
        else font = Font_F;
        
        // 点阵屏扫描逻辑，不能有任何 P0=0x00 的多余操作
        for(i = 0; i < 8; i++)
        {
            MatrixLED_ShowColumn(i, font[i]);
        }
    }
    else
    {
        // ----------------- 【模式2：数码管显示】 -----------------
        if(!MatrixCleared)
        {
            // 只在从点阵屏切回数码管的瞬间，发一次 0x00 彻底关闭点阵屏的 595 输出
            // 不能放在循环里一直发，否则会打乱数码管的时序
            MatrixLED_ShowColumn(0, 0x00);
            MatrixCleared = 1; 
        }

        // 纯净的数码管扫描逻辑
        Nixie(1, Min / 10);
        Nixie(2, Min % 10);
        Nixie(3, 10); 
        Nixie(4, Sec / 10);
        Nixie(5, Sec % 10);
        Nixie(6, 10); 
        Nixie(7, MiniSec / 10);
        Nixie(8, MiniSec % 10);
    }
}

// ================= 判分模块 =================
void Check_Result(void)
{
    unsigned int Total_CS = Sec * 100 + MiniSec; 
    char idata Buffer[32]; //将数组放入idata区域，分配更多的区域，否则会溢出

    sprintf(Buffer, "Time Stopped: %02d-%02d-%02d => ", (int)Min, (int)Sec, (int)MiniSec);
    UART_SendString(Buffer);

    if(Total_CS >= 950 && Total_CS <= 1050)
    {
        RankIndex = 1; 
        UART_SendString("Rank: S (Perfect!)\r\n");
    }
    else if((Total_CS >= 850 && Total_CS < 950) || (Total_CS > 1050 && Total_CS <= 1150))
    {
        RankIndex = 2; 
        UART_SendString("Rank: A (Good!)\r\n");
    }
    else
    {
        RankIndex = 3; 
        UART_SendString("Rank: F (Failed)\r\n");
    }
}