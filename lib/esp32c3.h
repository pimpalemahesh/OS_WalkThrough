#ifndef EMBER_ESP32C3_H
#define EMBER_ESP32C3_H
/*
 * ESP32-C3 register definitions used by Ember.
 *
 * Every address here is a HARDWARE FACT from the ESP32-C3 Technical Reference
 * Manual (the "IO MUX and GPIO Matrix", "Low-Power Management", and "Timer
 * Group" chapters). This header is ours — we link no vendor HAL; we only name
 * the few registers we actually poke.
 */
#include <stdint.h>

/*
 * MMIO accessors. A peripheral register is just a fixed memory address whose
 * reads/writes have side effects on hardware. 'volatile' is essential: it tells
 * the compiler "this access is real, never optimize it away or reorder it."
 */
static inline void     mmio_write(uint32_t addr, uint32_t val) { *(volatile uint32_t *)addr = val; }
static inline uint32_t mmio_read (uint32_t addr)               { return *(volatile uint32_t *)addr; }

/* ------------------------------------------------------------------ GPIO --- */
#define GPIO_BASE                 0x60004000u
#define GPIO_OUT_W1TS_REG         (GPIO_BASE + 0x008u)  /* write 1s -> drive pins HIGH      */
#define GPIO_OUT_W1TC_REG         (GPIO_BASE + 0x00Cu)  /* write 1s -> drive pins LOW       */
#define GPIO_ENABLE_W1TS_REG      (GPIO_BASE + 0x024u)  /* write 1s -> enable output driver */
#define GPIO_FUNC_OUT_SEL_CFG(n)  (GPIO_BASE + 0x554u + (n) * 4u)
#define GPIO_SIG_OUT_GPIO         128u   /* route the GPIO_OUT register bit straight to the pad */

/* --------------------------------------------------------------- IO MUX --- */
/* Each pad has a config register. On the C3 they are laid out linearly:
 * IO_MUX_GPIO(n) = base + 4*(n+1)  (verified: GPIO2->0x0C, GPIO8->0x24). */
#define IO_MUX_BASE               0x60009000u
#define IO_MUX_GPIO_REG(n)        (IO_MUX_BASE + 4u * ((n) + 1u))
#define IO_MUX_MCU_SEL_S          12u    /* function select; 1 = plain GPIO        */
#define IO_MUX_FUN_DRV_S          10u    /* drive strength; 2 = default (~20 mA)   */

/* ----------------------------------------------------------- Watchdogs --- */
/* The ROM bootloader arms several watchdogs before handing control to us.
 * If we don't disable them, the chip silently resets a few seconds in. Each
 * is write-protected behind a magic "unlock" key. */
#define RTC_CNTL_BASE             0x60008000u
#define RTC_WDTCONFIG0_REG        (RTC_CNTL_BASE + 0x090u)
#define RTC_WDTWPROTECT_REG       (RTC_CNTL_BASE + 0x0A8u)
#define RTC_WDT_WKEY              0x50D83AA1u
#define RTC_SWD_CONF_REG          (RTC_CNTL_BASE + 0x0ACu)
#define RTC_SWD_WPROTECT_REG      (RTC_CNTL_BASE + 0x0B0u)
#define RTC_SWD_WKEY              0x8F1D312Au
#define RTC_SWD_AUTO_FEED_EN      (1u << 31)

#define TIMG0_BASE                0x6001F000u
#define TIMG0_WDTCONFIG0_REG      (TIMG0_BASE + 0x048u)
#define TIMG0_WDTWPROTECT_REG     (TIMG0_BASE + 0x064u)
#define TIMG_WDT_WKEY             0x50D83AA1u

/* ----------------------------------------------------------- UART0 (console) --- */
/* UART0 is the console: the ROM already configured it (115200 baud) and routed it
 * to the USB-serial bridge, so we can just push bytes into its transmit FIFO. */
#define UART0_BASE                0x60000000u
#define UART_FIFO_REG             (UART0_BASE + 0x00u)  /* write a byte here to send it */
#define UART_STATUS_REG           (UART0_BASE + 0x1Cu)
#define UART_TXFIFO_CNT_S         16u   /* bits 16..25: how many bytes are waiting in TX FIFO */
#define UART_TXFIFO_CNT_M         0x3FFu
#define UART_TX_FIFO_SIZE         128u  /* TX FIFO depth in bytes */

/* ------------------------------------------- System clock gating (SYSTEM) --- */
#define SYSTEM_PERIP_CLK_EN0_REG  0x600C0010u
#define SYSTEM_PERIP_RST_EN0_REG  0x600C0018u
#define SYSTEM_SYSTIMER_CLK_EN    (1u << 29)   /* clock-enable / reset bit for SYSTIMER */

/* ------------------------------------------- SYSTIMER (periodic timer) ------ */
/* 64-bit counter clocked at 16 MHz; comparator 0 can fire a periodic alarm. */
#define SYSTIMER_BASE                 0x60023000u
#define SYSTIMER_CONF_REG             (SYSTIMER_BASE + 0x00u)
#define SYSTIMER_TARGET0_CONF_REG     (SYSTIMER_BASE + 0x34u)
#define SYSTIMER_COMP0_LOAD_REG       (SYSTIMER_BASE + 0x50u)
#define SYSTIMER_INT_ENA_REG          (SYSTIMER_BASE + 0x64u)
#define SYSTIMER_INT_CLR_REG          (SYSTIMER_BASE + 0x6Cu)
#define SYSTIMER_UNIT0_WORK_EN        (1u << 30)  /* CONF: run counter unit 0          */
#define SYSTIMER_TARGET0_WORK_EN      (1u << 24)  /* CONF: enable comparator 0         */
#define SYSTIMER_TARGET0_PERIOD_MODE  (1u << 30)  /* TARGET0_CONF: periodic alarm      */
#define SYSTIMER_TARGET0_PERIOD_MASK  0x03FFFFFFu /* TARGET0_CONF: 26-bit period field */
#define SYSTIMER_COMP0_LOAD           (1u << 0)   /* latch the new period/target       */
#define SYSTIMER_TARGET0_INT          (1u << 0)   /* int enable/clear bit for target 0 */
#define SYSTIMER_TICKS_PER_SEC        16000000u   /* 16 MHz */

/* ------------------------ CPU interrupt controller + matrix (INTERRUPT_CORE0) */
#define INTC_BASE                     0x600C2000u
#define INTC_SYSTIMER_T0_MAP_REG      (INTC_BASE + 0x094u)  /* route systimer-t0 -> a CPU line */
#define INTC_CPU_INT_ENABLE_REG       (INTC_BASE + 0x104u)
#define INTC_CPU_INT_TYPE_REG         (INTC_BASE + 0x108u)  /* 0 = level, 1 = edge */
#define INTC_CPU_INT_PRI_REG(n)       (INTC_BASE + 0x114u + (n) * 4u)
#define INTC_CPU_INT_THRESH_REG       (INTC_BASE + 0x194u)

#endif /* EMBER_ESP32C3_H */
