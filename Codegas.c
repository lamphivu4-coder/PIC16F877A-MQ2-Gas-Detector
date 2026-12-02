// Cau hinh Configuration Bits cho PIC16F877A
#pragma config FOSC = HS        // Thach anh ngoai toc do cao (> 4MHz, thuong la 20MHz)
#pragma config WDTE = OFF       // Tat Watchdog Timer
#pragma config PWRTE = ON       // Bat Power-up Timer
#pragma config BOREN = ON       // Bat Brown-out Reset
#pragma config LVP = OFF        // Tat nap dien ap thap (de dung chan RB3 binh thuong)
#pragma config CPD = OFF        // Tat bao ve bo nho EEPROM
#pragma config WRT = OFF        // Tat bao ve ghi Flash
#pragma config CP = OFF         // Tat bao ve code

#include <xc.h>
#include <stdio.h>

// Khai bao tan so thach anh (20MHz). Neu ban dung 8MHz thi sua thanh 8000000
#define _XTAL_FREQ 20000000

// Khai bao chan LCD khop voi so do nguyen ly
#define LCD_RS  RD1
#define LCD_EN  RD0
#define LCD_D4  RD4
#define LCD_D5  RD5
#define LCD_D6  RD6
#define LCD_D7  RD7

// Khai bao chan Coi va Den bao dong
#define BUZZER  RC2
#define LED_RED RB0

// Nguong canh bao khi gas (0 - 1023)
#define NGUONG_GAS 320

// ================= CAC HAM DIEU KHIEN LCD 4-BIT =================
void LCD_PulseEnable(void) {
    LCD_EN = 1;
    __delay_us(5);
    LCD_EN = 0;
    __delay_us(100);
}

void LCD_Send4Bit(unsigned char data) {
    LCD_D4 = (data >> 0) & 0x01;
    LCD_D5 = (data >> 1) & 0x01;
    LCD_D6 = (data >> 2) & 0x01;
    LCD_D7 = (data >> 3) & 0x01;
    LCD_PulseEnable();
}

void LCD_Command(unsigned char cmd) {
    LCD_RS = 0; // Che do gui lenh
    LCD_Send4Bit(cmd >> 4);   // Gui 4 bit cao
    LCD_Send4Bit(cmd & 0x0F); // Gui 4 bit thap
    if (cmd == 0x01 || cmd == 0x02) __delay_ms(2);
    else __delay_us(50);
}

void LCD_Char(unsigned char data) {
    LCD_RS = 1; // Che do gui du lieu (ky tu)
    LCD_Send4Bit(data >> 4);
    LCD_Send4Bit(data & 0x0F);
    __delay_us(50);
}

void LCD_String(const char* str) {
    while (*str) {
        LCD_Char(*str++);
    }
}

void LCD_SetCursor(unsigned char row, unsigned char col) {
    unsigned char address = (row == 1) ? (0x80 + col - 1) : (0xC0 + col - 1);
    LCD_Command(address);
}

void LCD_Init(void) {
    __delay_ms(40);

    LCD_RS = 0;
    LCD_EN = 0;

    // Khoi tao che do 8-bit
    LCD_Send4Bit(0x03);
    __delay_ms(5);

    LCD_Send4Bit(0x03);
    __delay_us(150);

    LCD_Send4Bit(0x03);
    __delay_us(150);

    // Chuyen sang che do 4-bit
    LCD_Send4Bit(0x02);
    __delay_us(150);

    // Cau hinh LCD
    LCD_Command(0x28); // 4-bit, 2 dong
    LCD_Command(0x0C); // Bat hien thi
    LCD_Command(0x06); // Tu dong tang con tro
    LCD_Command(0x01); // Xoa man hinh

    __delay_ms(5);
}

// ================= CAC HAM DOC CAM BIEN ADC =================
void ADC_Init(void) {
    // Cau hinh RA0 (AN0) lam ngo vao Analog, cac chan khac lam Digital
    // Can phai: ADFM = 1, Vref+ = VDD, Vref- = VSS (PCFG = 1110)
    ADCON1 = 0x8E;
    // Bat module ADC, xung clock Fosc/32, chon kenh AN0
    ADCON0 = 0x81;
}

unsigned int ADC_Read(unsigned char channel) {
    ADCON0 &= 0xC5;              // Xoa cac bit chon kenh cu
    ADCON0 |= (channel << 3);    // Chon kenh moi (kenh 0 la AN0)
    __delay_us(30);              // Thoi gian lay mau (Acquisition time)
    GO_nDONE = 1;                // Bat dau chuyen doi ADC
    while (GO_nDONE);            // Cho chuyen doi xong
    return ((unsigned int)ADRESH << 8) + ADRESL; // Tra ve gia tri 10-bit (0-1023)
}

// ================= CHUONG TRINH CHINH =================
void main(void) {
    unsigned int gia_tri_adc = 0;
    unsigned int phan_tram_gas = 0;
    char buffer[17]; // Mang chua chuoi ky tu hien thi len LCD (16 ky tu + '\0')

    // Cau hinh huong vao/ra (1 = Input, 0 = Output)
    TRISA = 0xFF; // Port A lam ngo vao doc cam bien
    TRISB = 0x00; // Port B xuat tin hieu dieu khien LCD
    TRISC = 0x00; // Port C xuat du lieu LCD
    TRISD = 0x00; // Port D dieu khien Coi va LED

    // Xoa trang thai ban dau cua cac Port
    PORTB = 0x00;
    PORTC = 0x00;
    PORTD = 0x00;

    // Khoi tao ADC va LCD
    ADC_Init();
    LCD_Init();

    LCD_SetCursor(1, 1);
    LCD_String("HE THONG BAO GAS");
    __delay_ms(1500);
    LCD_Command(0x01); // Xoa man hinh

    while (1) {
        // Doc gia tri cam bien MQ2 o kenh AN0 (RA0)
        gia_tri_adc = ADC_Read(0);

        // Quy doi ra phan tram (0% - 100%)
        // Dung kieu unsigned long (32-bit) de tranh tran so khi nhan voi 100
        phan_tram_gas = (unsigned int)(((unsigned long)gia_tri_adc * 100) / 1023);

        // Hien thi nong do len dong 1 LCD
        LCD_SetCursor(1, 1);
        sprintf(buffer, "Nong do Gas:%3u%%", phan_tram_gas);
        LCD_String(buffer);

        // Kiem tra nguong bao dong
        if (gia_tri_adc >= NGUONG_GAS) {
            LED_RED = 1; // Bat den do
            BUZZER = 1;  // Bat coi keu

            LCD_SetCursor(2, 1);
            LCD_String("CANH BAO: RO RI!");
        }
        else {
            LED_RED = 0; // Tat den do
            BUZZER = 0;  // Tat coi

            LCD_SetCursor(2, 1);
            LCD_String("Trang thai: TOT ");
        }

        __delay_ms(300);
    }
}
