/* C definitions matching the unmangled runner symbols in glue.c. */
#include "genesis_runtime.h"

M68KState g_cpu;
uint8_t g_rom[0x400000];
uint8_t g_ram[0x010000];

uint16_t m68k_read16(uint32_t addr) {
    addr &= 0xFFFFu;
    return (uint16_t)((g_ram[addr] << 8) | g_ram[addr + 1]);
}

void m68k_write16(uint32_t addr, uint16_t val) {
    addr &= 0xFFFFu;
    g_ram[addr] = (uint8_t)(val >> 8);
    g_ram[addr + 1] = (uint8_t)(val & 0xFFu);
}
