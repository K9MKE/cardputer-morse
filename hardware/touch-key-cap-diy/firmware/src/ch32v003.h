// Minimal CH32V003 register map: only what this firmware uses.
// Addresses and bits from WCH's CH32V003 reference manual (CH32V003RM).
#pragma once
#include <stdint.h>

#define REG32(addr) (*(volatile uint32_t *)(addr))
#define REG16(addr) (*(volatile uint16_t *)(addr))

// RCC
#define RCC_BASE 0x40021000u
#define RCC_CTLR      REG32(RCC_BASE + 0x00)
#define RCC_CFGR0     REG32(RCC_BASE + 0x04)
#define RCC_APB2PRSTR REG32(RCC_BASE + 0x0C)
#define RCC_APB1PRSTR REG32(RCC_BASE + 0x10)
#define RCC_AHBPCENR  REG32(RCC_BASE + 0x14)
#define RCC_APB2PCENR REG32(RCC_BASE + 0x18)
#define RCC_APB1PCENR REG32(RCC_BASE + 0x1C)
#define RCC_RSTSCKR   REG32(RCC_BASE + 0x24)
#define RCC_HSION   (1u << 0)
#define RCC_PLLON   (1u << 24)
#define RCC_PLLRDY  (1u << 25)
#define RCC_SW_MASK  3u
#define RCC_SW_PLL   2u
#define RCC_SWS_MASK (3u << 2)
#define RCC_SWS_PLL  (2u << 2)
#define RCC_ADCPRE_MASK (0x1Fu << 11)
#define RCC_LSION   (1u << 0)   // in RSTSCKR
#define RCC_LSIRDY  (1u << 1)
#define RCC_APB2_AFIO  (1u << 0)
#define RCC_APB2_IOPA  (1u << 2)
#define RCC_APB2_IOPC  (1u << 4)
#define RCC_APB2_IOPD  (1u << 5)
#define RCC_APB2_ADC1  (1u << 9)
#define RCC_APB1_I2C1  (1u << 21)

// GPIO (one 4-bit field per pin in CFGLR, as on the STM32F1)
typedef struct {
    volatile uint32_t CFGLR, CFGHR, INDR, OUTDR, BSHR, BCR, LCKR;
} gpio_t;
#define GPIOA ((gpio_t *)0x40010800u)
#define GPIOC ((gpio_t *)0x40011000u)
#define GPIOD ((gpio_t *)0x40011400u)
enum {
    PIN_ANALOG = 0x0,
    PIN_IN_PULL = 0x8,      // pull-up when OUTDR bit is 1, pull-down when 0
    PIN_OUT_PP = 0x2,       // push-pull, 2 MHz
    PIN_OUT_OD = 0x6,       // open drain, 2 MHz
    PIN_AF_OD = 0xD,        // alternate function, open drain, 10 MHz
};

// ADC1
#define ADC_BASE 0x40012400u
#define ADC_STATR   REG32(ADC_BASE + 0x00)
#define ADC_CTLR1   REG32(ADC_BASE + 0x04)
#define ADC_CTLR2   REG32(ADC_BASE + 0x08)
#define ADC_SAMPTR2 REG32(ADC_BASE + 0x10)
#define ADC_RSQR1   REG32(ADC_BASE + 0x2C)
#define ADC_RSQR2   REG32(ADC_BASE + 0x30)
#define ADC_RSQR3   REG32(ADC_BASE + 0x34)
#define ADC_RDATAR  REG32(ADC_BASE + 0x4C)
#define ADC_EOC     (1u << 1)
#define ADC_ADON    (1u << 0)
#define ADC_CAL     (1u << 2)
#define ADC_RSTCAL  (1u << 3)
#define ADC_EXTSEL_SW (7u << 17)
#define ADC_SWSTART (1u << 22)

// I2C1 (16-bit registers on 32-bit spacing)
#define I2C_BASE 0x40005400u
#define I2C_CTLR1  REG16(I2C_BASE + 0x00)
#define I2C_CTLR2  REG16(I2C_BASE + 0x04)
#define I2C_OADDR1 REG16(I2C_BASE + 0x08)
#define I2C_OADDR2 REG16(I2C_BASE + 0x0C)
#define I2C_DATAR  REG16(I2C_BASE + 0x10)
#define I2C_STAR1  REG16(I2C_BASE + 0x14)
#define I2C_STAR2  REG16(I2C_BASE + 0x18)
#define I2C_CKCFGR REG16(I2C_BASE + 0x1C)
#define I2C_CTLR1_PE    (1u << 0)
#define I2C_CTLR1_STOP  (1u << 9)
#define I2C_CTLR1_ACK   (1u << 10)
#define I2C_CTLR1_SWRST (1u << 15)
#define I2C_CTLR2_ITERREN (1u << 8)
#define I2C_CTLR2_ITEVTEN (1u << 9)
#define I2C_CTLR2_ITBUFEN (1u << 10)
#define I2C_STAR1_ADDR  (1u << 1)
#define I2C_STAR1_STOPF (1u << 4)
#define I2C_STAR1_RXNE  (1u << 6)
#define I2C_STAR1_TXE   (1u << 7)
#define I2C_STAR1_BERR  (1u << 8)
#define I2C_STAR1_ARLO  (1u << 9)
#define I2C_STAR1_AF    (1u << 10)
#define I2C_STAR1_OVR   (1u << 11)
#define I2C_STAR2_BUSY  (1u << 1)
#define I2C_STAR2_TRA   (1u << 2)

// Flash (fast 64-byte page erase and program)
#define FLASH_BASE_R 0x40022000u
#define FLASH_ACTLR    REG32(FLASH_BASE_R + 0x00)
#define FLASH_KEYR     REG32(FLASH_BASE_R + 0x04)
#define FLASH_STATR    REG32(FLASH_BASE_R + 0x0C)
#define FLASH_CTLR     REG32(FLASH_BASE_R + 0x10)
#define FLASH_ADDR     REG32(FLASH_BASE_R + 0x14)
#define FLASH_MODEKEYR REG32(FLASH_BASE_R + 0x24)
#define FLASH_KEY1 0x45670123u
#define FLASH_KEY2 0xCDEF89ABu
#define FLASH_STATR_BSY (1u << 0)
#define FLASH_STATR_EOP (1u << 5)
#define FLASH_CTLR_STRT     (1u << 6)
#define FLASH_CTLR_LOCK     (1u << 7)
#define FLASH_CTLR_FLOCK    (1u << 15)
#define FLASH_CTLR_PAGE_PG  (1u << 16)
#define FLASH_CTLR_PAGE_ER  (1u << 17)
#define FLASH_CTLR_BUF_LOAD (1u << 18)
#define FLASH_CTLR_BUF_RST  (1u << 19)

// Independent watchdog (LSI, 128 kHz)
#define IWDG_CTLR  REG32(0x40003000u)
#define IWDG_PSCR  REG32(0x40003004u)
#define IWDG_RLDR  REG32(0x40003008u)
#define IWDG_STATR REG32(0x4000300Cu)

// QingKe V2 core: interrupt controller and system timer
#define PFIC_IENR(n) REG32(0xE000E100u + 4u * (n))
#define PFIC_IPRIOR(n) (*(volatile uint8_t *)(0xE000E400u + (n)))
#define STK_CTLR REG32(0xE000F000u)
#define STK_SR   REG32(0xE000F004u)
#define STK_CNT  REG32(0xE000F008u)
#define STK_CMP  REG32(0xE000F010u)

enum { IRQ_SYSTICK = 12, IRQ_I2C1_EV = 30, IRQ_I2C1_ER = 31 };

static inline void irq_enable(unsigned n) { PFIC_IENR(n / 32u) = 1u << (n % 32u); }
static inline void irq_off(void) { __asm volatile ("csrci mstatus, 8" ::: "memory"); }
static inline void irq_on(void) { __asm volatile ("csrsi mstatus, 8" ::: "memory"); }
