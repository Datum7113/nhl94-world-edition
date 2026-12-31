#include "nhl94_world/nhl94_bugfix_hook.h"

#include "nhl94_world/nhl94_bugfix.hpp"
#include "nhl94_world/nhl94_world_bridge.h"

extern "C" {
#include "genesis_runtime.h"
}

#include <cstring>
#include <string>

namespace {

bool g_keep_second = false;
uint32_t g_assist_base = 0;
uint16_t g_saved_second = 0;

uint16_t ram16(uint32_t addr) {
    return m68k_read16(addr);
}

void write16(uint32_t addr, uint16_t value) {
    m68k_write16(addr, value);
}

void maybe_hold_second_assist(uint32_t pc_shift) {
    (void)pc_shift;
    g_keep_second = false;
    if (nhl94_world_classic_quirks()) {
        return;
    }
    const uint32_t base = g_cpu.A[0];
    const uint16_t first = ram16(base + 26u);
    const uint16_t second = ram16(base + 28u);
    if (nhl94_world::second_assist_keep_previous(static_cast<uint16_t>(g_cpu.D[0]), first, 0)) {
        g_keep_second = true;
        g_assist_base = base;
        g_saved_second = second;
    }
}

void restore_second_assist() {
    if (!g_keep_second || g_cpu.A[0] != g_assist_base) {
        g_keep_second = false;
        return;
    }
    write16(g_assist_base + 28u, g_saved_second);
    g_keep_second = false;
}

}  // namespace

extern "C" int nhl94_world_instruction_hook(uint32_t pc) {
    switch (pc) {
        case nhl94_world::kPlayoffTeammatesBeq:
            if (nhl94_world::playoff_preserve_teammates(ram16(nhl94_world::kPojoyWram))) {
                g_cpu.SR = static_cast<uint16_t>(g_cpu.SR & ~(1u << 2));
            }
            return 0;
        case nhl94_world::kCheckDoubleAsl: {
            const uint16_t d0 = static_cast<uint16_t>(g_cpu.D[0]);
            const uint16_t next =
                nhl94_world::check_d0_before_double(d0, nhl94_world_classic_quirks());
            g_cpu.D[0] = (g_cpu.D[0] & 0xFFFF0000u) | next;
            return 0;
        }
        case nhl94_world::kHotColdIndexRead: {
            const uint16_t index = static_cast<uint16_t>(g_cpu.D[1]);
            const uint16_t rating = ram16(nhl94_world::kHotColdRatingWram);
            const uint16_t next =
                nhl94_world::hot_cold_table_index(index, rating, nhl94_world_classic_quirks());
            g_cpu.D[1] = (g_cpu.D[1] & 0xFFFF0000u) | next;
            return 0;
        }
        case nhl94_world::kAssistShiftHome:
        case nhl94_world::kAssistShiftAway:
            maybe_hold_second_assist(pc);
            return 0;
        case nhl94_world::kAssistShiftHomeNext:
        case nhl94_world::kAssistShiftAwayNext:
            restore_second_assist();
            return 0;
        default:
            return 0;
    }
}

extern "C" int nhl94_world_apply_bugfix_patches(uint8_t* rom, size_t rom_size, int classic_quirks,
                                                char* err, int err_len) {
    std::string error;
    if (!nhl94_world::apply_nhl94_bugfix_patches(rom, rom_size, classic_quirks, error)) {
        if (err && err_len > 0) {
            std::strncpy(err, error.c_str(), static_cast<size_t>(err_len - 1));
            err[err_len - 1] = '\0';
        }
        return 0;
    }
    if (err && err_len > 0) {
        err[0] = '\0';
    }
    return 1;
}
