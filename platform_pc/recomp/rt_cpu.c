/*
 * rt_cpu.c - runtime of the translated assembly (dprecomp.py): register
 * file, indirect calls by host address, BIOS calls, I/O register hooks.
 */
#include "cpu.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rcglue.h"

Cpu rc_cpu;
int gFnTrace;
u32 gFnRing[FNTRACE_N][5];
unsigned gFnPos;
int gLoopBudget = 1 << 24;

/* PC layer hooks (platform_pc/nitro) */
void pc_g3_write(u32 addr, u32 value);
void pc_vram_sync(void);
void pc_warn(const char *fmt, ...);
void pc_log_backtrace(const char *tag);

/* ------------------------------------------------------------ DS stack */

/* The translated code's stack (r13): 1 MiB of host memory, 32-bit
 * addressable like everything in this program. */
static u32 s_ds_stack[(1u << 20) / 4] __attribute__((aligned(16)));

__attribute__((constructor(101))) static void rc_cpu_init(void) {
    rc_cpu.r[13] = SA(&s_ds_stack[sizeof s_ds_stack / 4 - 16]);
    rc_cpu.cpsr_ctl = 0x1F;          /* system mode, IRQs enabled */
    gFnTrace = getenv("PDP_FNTRACE") != NULL;
}

/* -------------------------------------------------------- indirect calls */

#define HASH_BITS 16
#define HASH_SIZE (1u << HASH_BITS)
static struct { u32 addr; void (*fn)(void); } s_hash[HASH_SIZE];
static unsigned s_count;

static unsigned hash32(u32 a) {
    return (a * 2654435761u) >> (32 - HASH_BITS);
}

void rc_register(const RcDispatch *table, unsigned count) {
    for (unsigned i = 0; i < count; i++) {
        u32 a = table[i].addr & ~1u;
        unsigned h = hash32(a);
        while (s_hash[h].addr != 0 && s_hash[h].addr != a) {
            h = (h + 1) & (HASH_SIZE - 1);
        }
        if (s_hash[h].addr == 0) {
            if (++s_count > HASH_SIZE * 3 / 4) {
                fprintf(stderr, "rc_register: dispatch table full\n");
                abort();
            }
        }
        s_hash[h].addr = a;
        s_hash[h].fn = table[i].fn;
    }
}

void (*rc_lookup(u32 addr))(void) {
    u32 a = addr & ~1u;
    unsigned h = hash32(a);
    while (s_hash[h].addr != 0) {
        if (s_hash[h].addr == a) {
            return s_hash[h].fn;
        }
        h = (h + 1) & (HASH_SIZE - 1);
    }
    return NULL;
}

static void rc_dump_trace(void) {
    if (!gFnTrace) {
        return;
    }
    fprintf(stderr, "last translated functions (DS address, lr):\n");
    const char *e = getenv("PDP_FNTRACE");
    unsigned show = e && atoi(e) > 1 ? (unsigned)atoi(e) : 32;
    for (unsigned i = 0; i < show && i < FNTRACE_N && i < gFnPos; i++) {
        unsigned k = (gFnPos - 1 - i) % FNTRACE_N;
        fprintf(stderr, "  %08X  lr=%08X r0=%08X r1=%08X sp=%08X\n", gFnRing[k][0], gFnRing[k][1],
                gFnRing[k][2], gFnRing[k][3], gFnRing[k][4]);
    }
}

/* crash_pc.c: after a host exception */
void rc_crash_report(void) {
    fprintf(stderr, "translated code: r0-r3 %08X %08X %08X %08X sp=%08X lr=%08X\n",
            R(0), R(1), R(2), R(3), SP, LR);
    fprintf(stderr, "translated code: r4-r11 %08X %08X %08X %08X %08X %08X %08X %08X\n",
            R(4), R(5), R(6), R(7), R(8), R(9), R(10), R(11));
    for (int r = 4; r <= 7; r++) {
        u32 a = R(r);
        if (a >= 0x02000000u && a < 0x02400000u) {
            fprintf(stderr, "  [r%d] %08X %08X %08X %08X %08X %08X %08X %08X\n", r,
                    rd32(a), rd32(a + 4), rd32(a + 8), rd32(a + 12), rd32(a + 16), rd32(a + 20), rd32(a + 24), rd32(a + 28));
        }
    }
    rc_dump_trace();
}

/* Overlay functions by DS address: the entry of the overlay loaded now. */
static const RcOvlDispatch *s_ovl_tab;
static unsigned s_ovl_count;
int pc_overlay_loaded(unsigned id);   /* fs_nitro_pc.c */

void rc_register_overlays(const RcOvlDispatch *table, unsigned count) {
    s_ovl_tab = table;
    s_ovl_count = count;
}

static void (*rc_lookup_overlay(u32 addr))(void) {
    u32 a = addr & ~1u;
    for (unsigned i = 0; i < s_ovl_count; i++) {
        if (s_ovl_tab[i].addr == a && pc_overlay_loaded(s_ovl_tab[i].overlay)) {
            return s_ovl_tab[i].fn;
        }
    }
    return NULL;
}

void call_addr(u32 addr) {
    void (*fn)(void) = rc_lookup(addr);
    if (fn == NULL && addr >= 0x02000000u && addr < 0x02400000u) {
        fn = rc_lookup_overlay(addr);   /* raw DS address of an overlay function */
    }
    if (fn == NULL) {
        fprintf(stderr, "call_addr: no function at 0x%08X (lr=%08X)\n", addr, LR);
        rc_dump_trace();
        pc_log_backtrace("call_addr");
        abort();
    }
    fn();
}

void unimpl(const char *where, const char *text) {
    fprintf(stderr, "untranslated instruction in %s: %s\n", where, text);
    abort();
}

u32 tb_bad(u32 a) {
    fprintf(stderr, "switch table read outside its function at 0x%08X\n", a);
    rc_dump_trace();
    abort();
}

void loop_tick(void) {
    /* a backward branch taken 16M times without a call: most likely a
     * busy-wait on a hardware flag the PC layer never sets */
    gLoopBudget = 1 << 24;
    static int warned;
    if (warned++ < 8) {
        pc_warn("translated code: long loop (busy wait on hardware?) lr=%08X", LR);
    }
}

/* ------------------------------------------------------------- CPU state */

u32 cpsr_read(void) {
    return (g.n << 31) | (g.z << 30) | (g.c << 29) | (g.v << 28) | g.cpsr_ctl;
}

void cpsr_write(u32 v, u32 mask) {
    if (mask & 0xFF000000u) {
        g.n = v >> 31 & 1;
        g.z = v >> 30 & 1;
        g.c = v >> 29 & 1;
        g.v = v >> 28 & 1;
    }
    if (mask & 0xFFu) {
        g.cpsr_ctl = (g.cpsr_ctl & ~0xFFu) | (v & 0xFFu);
    }
}

u32 cp15_read(u32 crn, u32 crm, u32 op2) {
    if (crn == 9 && crm == 1) {
        return op2 ? 0x00000020u : 0x027E000Au;     /* ITCM / DTCM regions */
    }
    return 0;
}

void cp15_write(u32 crn, u32 crm, u32 op2, u32 v) {
    (void)crn; (void)crm; (void)op2; (void)v;       /* caches, protection: no effect */
}

/* ------------------------------------------------------------------ BIOS */

static void lz77(u32 src, u32 dst) {
    u32 size = rd32(src) >> 8, out = 0;
    src += 4;
    while (out < size) {
        u32 flags = rd8(src++);
        for (int i = 0; i < 8 && out < size; i++, flags <<= 1) {
            if (flags & 0x80) {
                u32 b1 = rd8(src++), b2 = rd8(src++);
                u32 n = (b1 >> 4) + 3, disp = (((b1 & 0xF) << 8) | b2) + 1;
                while (n-- && out < size) {
                    *(u8 *)(uintptr_t)(dst + out) = *(u8 *)(uintptr_t)(dst + out - disp);
                    out++;
                }
            } else {
                *(u8 *)(uintptr_t)(dst + out++) = (u8)rd8(src++);
            }
        }
    }
}

static void rl(u32 src, u32 dst) {
    u32 size = rd32(src) >> 8, out = 0;
    src += 4;
    while (out < size) {
        u32 f = rd8(src++);
        if (f & 0x80) {
            u32 n = (f & 0x7F) + 3, v = rd8(src++);
            while (n-- && out < size) {
                *(u8 *)(uintptr_t)(dst + out++) = (u8)v;
            }
        } else {
            u32 n = (f & 0x7F) + 1;
            while (n-- && out < size) {
                *(u8 *)(uintptr_t)(dst + out++) = (u8)rd8(src++);
            }
        }
    }
}

static u16 crc16(u16 crc, u32 p, u32 len) {
    static const u16 val[8] = { 0xC0C1, 0xC181, 0xC301, 0xC601, 0xCC01, 0xD801, 0xF001, 0xA001 };
    for (u32 i = 0; i < len; i++) {
        crc ^= (u16)rd8(p + i);
        for (int j = 0; j < 8; j++) {
            int carry = crc & 1;
            crc >>= 1;
            if (carry) {
                crc ^= (u16)(val[j] << (7 - j));
            }
        }
    }
    return crc;
}

void rc_bios_wait_vblank(void);   /* rt_native.c: OS_WaitVBlankIntr of the PC layer */

void swi_call(u32 n) {
    switch (n) {
    case 0x03:                       /* WaitByLoop */
        return;
    case 0x04:                       /* IntrWait */
    case 0x05:                       /* VBlankIntrWait */
    case 0x06:                       /* Halt */
        rc_bios_wait_vblank();
        return;
    case 0x09: {                     /* Div */
        s32 num = (s32)R(0), den = (s32)R(1);
        if (den == 0) {
            R(0) = num < 0 ? (u32)-1 : 1;
            R(1) = (u32)num;
            return;
        }
        s32 q = (s32)((s64)num / den);
        R(1) = (u32)(s32)((s64)num % den);
        R(0) = (u32)q;
        R(3) = (u32)(q < 0 ? -q : q);
        return;
    }
    case 0x0B: {                     /* CpuSet(src, dst, cnt) */
        u32 src = R(0), dst = R(1), cnt = R(2);
        u32 count = cnt & 0x1FFFFF;
        int fill = (cnt >> 24) & 1, wide = (cnt >> 26) & 1;
        u32 fillv = wide ? rd32(src) : rd16(src);
        for (u32 i = 0; i < count; i++) {
            if (wide) {
                wr32(dst + 4 * i, fill ? fillv : rd32(src + 4 * i));
            } else {
                wr16(dst + 2 * i, fill ? fillv : rd16(src + 2 * i));
            }
        }
        return;
    }
    case 0x0C: {                     /* CpuFastSet */
        u32 src = R(0), dst = R(1), cnt = R(2);
        u32 count = ((cnt & 0x1FFFFF) + 7) & ~7u;
        int fill = (cnt >> 24) & 1;
        u32 fillv = rd32(src);
        for (u32 i = 0; i < count; i++) {
            wr32(dst + 4 * i, fill ? fillv : rd32(src + 4 * i));
        }
        return;
    }
    case 0x0D: {                     /* Sqrt */
        u32 v = R(0), r = 0, bit = 1u << 30;
        while (bit > v) {
            bit >>= 2;
        }
        while (bit) {
            if (v >= r + bit) {
                v -= r + bit;
                r = (r >> 1) + bit;
            } else {
                r >>= 1;
            }
            bit >>= 2;
        }
        R(0) = r;
        return;
    }
    case 0x0E:
        R(0) = crc16((u16)R(0), R(1), R(2));
        return;
    case 0x0F:
        R(0) = 0;
        return;
    case 0x11:
    case 0x12:
        lz77(R(0), R(1));
        return;
    case 0x14:
    case 0x15:
        rl(R(0), R(1));
        return;
    }
    fprintf(stderr, "BIOS call 0x%02X not implemented (lr=%08X)\n", n, LR);
    abort();
}

/* --------------------------------------------------------- I/O registers */

/* Hardware divider and square root (0x04000280-0x040002BC): results are
 * computed when read, from the operands written. */
#define IO32(a) (*(volatile u32 *)(uintptr_t)(a))
#define IO16(a) (*(volatile u16 *)(uintptr_t)(a))

static void div_update(void) {
    u32 cnt = IO16(0x04000280) & 3;
    s64 num, den;
    if (cnt == 0) {
        num = (s32)IO32(0x04000290);
        den = (s32)IO32(0x04000298);
    } else if (cnt == 1) {
        num = (s64)((u64)IO32(0x04000294) << 32 | IO32(0x04000290));
        den = (s32)IO32(0x04000298);
    } else {
        num = (s64)((u64)IO32(0x04000294) << 32 | IO32(0x04000290));
        den = (s64)((u64)IO32(0x0400029C) << 32 | IO32(0x04000298));
    }
    s64 q, r;
    if (den == 0) {
        q = num < 0 ? 1 : -1;
        r = num;
    } else if (num == INT64_MIN && den == -1) {
        q = num;
        r = 0;
    } else {
        q = num / den;
        r = num % den;
    }
    IO32(0x040002A0) = (u32)q;
    IO32(0x040002A4) = (u32)((u64)q >> 32);
    IO32(0x040002A8) = (u32)r;
    IO32(0x040002AC) = (u32)((u64)r >> 32);
}

static void sqrt_update(void) {
    u64 v = (IO16(0x040002B0) & 1) ? ((u64)IO32(0x040002BC) << 32 | IO32(0x040002B8)) : IO32(0x040002B8);
    u64 r = 0, bit = 1ull << 62;
    while (bit > v) {
        bit >>= 2;
    }
    while (bit) {
        if (v >= r + bit) {
            v -= r + bit;
            r = (r >> 1) + bit;
        } else {
            r >>= 1;
        }
        bit >>= 2;
    }
    IO32(0x040002B4) = (u32)r;
}

static void io_after_write(u32 a) {
    if (a >= 0x04000280 && a < 0x040002B0) {
        div_update();
    } else if (a >= 0x040002B0 && a < 0x040002C0) {
        sqrt_update();
    } else if (a >= 0x04000240 && a < 0x0400024A) {
        pc_vram_sync();
    }
}

/* native C reads the divider / square-root results through these
 * (registers.h, PLATFORM_PC block) */
void *pc_cp_result(u32 a) {
    if (a < 0x040002B0) {
        div_update();
    } else {
        sqrt_update();
    }
    return (void *)(uintptr_t)a;
}

void pc_g3_flush(void);
static inline void io_before_read(u32 a) {
    if (a >= 0x04000600 && a < 0x040006A4) {
        pc_g3_flush();            /* geometry results / status */
    }
}

u32 io_r32(u32 a) { io_before_read(a); return IO32(a & ~3u); }
u32 io_r16(u32 a) { io_before_read(a); return IO16(a & ~1u); }
u32 io_r8(u32 a) { io_before_read(a); return *(volatile u8 *)(uintptr_t)a; }

void io_w32(u32 a, u32 v) {
    a &= ~3u;
    if (a >= 0x04000400 && a < 0x04000600) {
        IO32(a) = v;
        pc_g3_write(a, v);
        return;
    }
    IO32(a) = v;
    io_after_write(a);
}

void io_w16(u32 a, u32 v) {
    a &= ~1u;
    IO16(a) = (u16)v;
    if (a >= 0x04000400 && a < 0x04000600) {
        pc_g3_write(a & ~3u, IO32(a & ~3u));
        return;
    }
    io_after_write(a);
}

void io_w8(u32 a, u32 v) {
    *(volatile u8 *)(uintptr_t)a = (u8)v;
    io_after_write(a);
}
