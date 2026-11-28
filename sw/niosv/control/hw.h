#ifndef HW_H
#define HW_H

/* Acceso a perifericos del Nios V con punteros a las bases de system.h. */
#include <stdint.h>

#include "system.h"

#define REG(base, off) (*(volatile uint32_t *)((uintptr_t)(base) + (off)))

#ifndef CPU_TIMER_SW_AGENT_BASE
#define CPU_TIMER_SW_AGENT_BASE 0xFF202100u
#endif
#define MTIME_LO REG(CPU_TIMER_SW_AGENT_BASE, 0x0)
#define CLK_HZ   50000000u

#endif
