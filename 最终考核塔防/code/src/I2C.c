/**
 * @file    I2C.c
 * @brief   软件模拟 I2C（SCL/SDA 位操作），供 AT24C02 等器件使用；包含 STC89C5xRC 寄存器定义
 */
#include <STC89C5xRC.H>

sbit I2C_SCL = P2^1;
sbit I2C_SDA = P2^0;

void I2C_Start(void)
{
    I2C_SDA = 1;
    I2C_SCL = 1;
    I2C_SDA = 0;
    I2C_SCL = 0;
}

void I2C_Stop(void)
{
    I2C_SDA = 0;
    I2C_SCL = 1;
    I2C_SDA = 1;
}

void I2C_SendByte(unsigned char Byte)
{
    unsigned char i;
    for (i = 0; i < 8; i++) {
        I2C_SDA = Byte & (0x80u >> i);
        I2C_SCL = 1;
        I2C_SCL = 0;
    }
}

unsigned char I2C_ReceiveByte(void)
{
    unsigned char i, Byte = 0x00;
    I2C_SDA = 1;
    for (i = 0; i < 8; i++) {
        I2C_SCL = 1;
        if (I2C_SDA) {
            Byte |= (0x80u >> i);
        }
        I2C_SCL = 0;
    }
    return Byte;
}

void I2C_SendAck(unsigned char AckBit)
{
    I2C_SDA = AckBit;
    I2C_SCL = 1;
    I2C_SCL = 0;
}

unsigned char I2C_ReceiveAck(void)
{
    unsigned char AckBit;
    I2C_SDA = 1;
    I2C_SCL = 1;
    AckBit = (unsigned char)I2C_SDA;
    I2C_SCL = 0;
    return AckBit;
}
