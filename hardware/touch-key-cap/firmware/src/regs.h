// Minimal STM32F042 register map: only what this firmware uses (RM0091).
#pragma once
#include <stdint.h>

#define REG(addr) (*(volatile uint32_t *)(addr))

// RCC
#define RCC_BASE 0x40021000u
#define RCC_CR      REG(RCC_BASE + 0x00)
#define RCC_CFGR    REG(RCC_BASE + 0x04)
#define RCC_AHBENR  REG(RCC_BASE + 0x14)
#define RCC_APB2ENR REG(RCC_BASE + 0x18)
#define RCC_APB1ENR REG(RCC_BASE + 0x1C)
#define RCC_CSR     REG(RCC_BASE + 0x24)
#define RCC_CFGR3   REG(RCC_BASE + 0x30)
#define RCC_CR2     REG(RCC_BASE + 0x34)
#define RCC_AHBENR_IOPA (1u << 17)
#define RCC_AHBENR_IOPB (1u << 18)
#define RCC_AHBENR_IOPF (1u << 22)
#define RCC_AHBENR_TSC  (1u << 24)
#define RCC_APB1ENR_I2C1 (1u << 21)
#define RCC_CR2_HSI48ON  (1u << 16)
#define RCC_CR2_HSI48RDY (1u << 17)
#define RCC_CSR_LSION  (1u << 0)

// GPIO
typedef struct {
    volatile uint32_t MODER, OTYPER, OSPEEDR, PUPDR, IDR, ODR, BSRR, LCKR, AFR[2], BRR;
} gpio_t;
#define GPIOA ((gpio_t *)0x48000000u)
#define GPIOB ((gpio_t *)0x48000400u)
#define GPIOF ((gpio_t *)0x48001400u)

// TSC
#define TSC_BASE 0x40024000u
#define TSC_CR     REG(TSC_BASE + 0x00)
#define TSC_ICR    REG(TSC_BASE + 0x08)
#define TSC_ISR    REG(TSC_BASE + 0x0C)
#define TSC_IOHCR  REG(TSC_BASE + 0x10)
#define TSC_IOSCR  REG(TSC_BASE + 0x20)
#define TSC_IOCCR  REG(TSC_BASE + 0x28)
#define TSC_IOGCSR REG(TSC_BASE + 0x30)
#define TSC_IOGCR(g) REG(TSC_BASE + 0x34 + 4u * ((g) - 1u))
#define TSC_EOAF (1u << 0)
#define TSC_MCEF (1u << 1)
#define TSC_BIT(g, io) (1u << (((g) - 1u) * 4u + ((io) - 1u)))

// I2C1
#define I2C1_BASE 0x40005400u
#define I2C1_CR1     REG(I2C1_BASE + 0x00)
#define I2C1_CR2     REG(I2C1_BASE + 0x04)
#define I2C1_OAR1    REG(I2C1_BASE + 0x08)
#define I2C1_TIMINGR REG(I2C1_BASE + 0x10)
#define I2C1_ISR     REG(I2C1_BASE + 0x18)
#define I2C1_ICR     REG(I2C1_BASE + 0x1C)
#define I2C1_RXDR    REG(I2C1_BASE + 0x24)
#define I2C1_TXDR    REG(I2C1_BASE + 0x28)
#define I2C_CR1_PE      (1u << 0)
#define I2C_CR1_TXIE    (1u << 1)
#define I2C_CR1_RXIE    (1u << 2)
#define I2C_CR1_ADDRIE  (1u << 3)
#define I2C_CR1_STOPIE  (1u << 5)
#define I2C_CR1_ERRIE   (1u << 7)
#define I2C_CR1_NOSTRETCH (1u << 17)
#define I2C_ISR_TXE   (1u << 0)
#define I2C_ISR_TXIS  (1u << 1)
#define I2C_ISR_RXNE  (1u << 2)
#define I2C_ISR_ADDR  (1u << 3)
#define I2C_ISR_NACKF (1u << 4)
#define I2C_ISR_STOPF (1u << 5)
#define I2C_ISR_BERR  (1u << 8)
#define I2C_ISR_ARLO  (1u << 9)
#define I2C_ISR_OVR   (1u << 10)
#define I2C_ISR_BUSY  (1u << 15)
#define I2C_ISR_DIR   (1u << 16)
#define I2C1_IRQn 23

// FLASH
#define FLASH_BASE_R 0x40022000u
#define FLASH_ACR  REG(FLASH_BASE_R + 0x00)
#define FLASH_KEYR REG(FLASH_BASE_R + 0x04)
#define FLASH_SR   REG(FLASH_BASE_R + 0x0C)
#define FLASH_CR   REG(FLASH_BASE_R + 0x10)
#define FLASH_AR   REG(FLASH_BASE_R + 0x14)
#define FLASH_SR_BSY (1u << 0)
#define FLASH_SR_EOP (1u << 5)
#define FLASH_CR_PG   (1u << 0)
#define FLASH_CR_PER  (1u << 1)
#define FLASH_CR_STRT (1u << 6)
#define FLASH_CR_LOCK (1u << 7)

// IWDG
#define IWDG_KR  REG(0x40003000u)
#define IWDG_PR  REG(0x40003004u)
#define IWDG_RLR REG(0x40003008u)
#define IWDG_SR  REG(0x4000300Cu)

// Cortex-M0
#define SYST_CSR  REG(0xE000E010u)
#define SYST_RVR  REG(0xE000E014u)
#define SYST_CVR  REG(0xE000E018u)
#define NVIC_ISER REG(0xE000E100u)
#define NVIC_IPR(n) REG(0xE000E400u + 4u * ((n) / 4u))
#define SCB_AIRCR REG(0xE000ED0Cu)
