/* Stub of the upstream runner header declarations the world hook includes.
 * These match segagenesisrecomp/runner/include/genesis_runtime.h at the pinned
 * NHL94Recomp commit: C declarations with no extern "C" guard. The linkage
 * check compiles the real hook against this stub and a C definition of g_rom,
 * so an MSVC build fails if the hook includes the header with C++ linkage. */
#pragma once

#include <stdint.h>

typedef struct M68KState {
    uint32_t D[8];
    uint32_t A[8];
    uint16_t SR;
    uint32_t PC;
    uint32_t USP;
} M68KState;

extern M68KState g_cpu;
extern uint8_t g_rom[0x400000];
extern uint8_t g_ram[0x010000];

uint16_t m68k_read16(uint32_t addr);
void m68k_write16(uint32_t addr, uint16_t val);
