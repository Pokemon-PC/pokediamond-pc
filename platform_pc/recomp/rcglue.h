/*
 * rcglue.h - what the generated adapters (gen_glue.py) need: the ARM
 * register file of the translated code and the indirect-call table.
 * Included after game sources: only rc_/RC_ names, no typedefs of u32 & co.
 */
#ifndef PD_RCGLUE_H
#define PD_RCGLUE_H

#include <stdint.h>
#include <string.h>

typedef struct RcDispatch {
    unsigned addr;          /* host address of a function (native or entry) */
    void (*fn)(void);       /* its register-level form */
} RcDispatch;

void rc_register(const RcDispatch *table, unsigned count);

/* Overlay functions by DS address (overlays share their address ranges):
 * used only for raw DS addresses found in data (see call_addr, rt_cpu.c). */
typedef struct RcOvlDispatch {
    unsigned addr;          /* DS address (Thumb bit cleared) */
    unsigned overlay;       /* FSOverlayID */
    void (*fn)(void);
} RcOvlDispatch;

void rc_register_overlays(const RcOvlDispatch *table, unsigned count);

#ifndef PD_RECOMP_CPU_H     /* cpu.h (runtime) declares it with its own type */
extern struct RcCpu {
    unsigned r[16];
    unsigned n, z, c, v;
    unsigned cpsr_ctl, spsr;
} rc_cpu;
#endif

#define RC_R(i) rc_cpu.r[i]
/* argument word i of a call: r0-r3, then the DS stack */
#define RC_ARG(i) ((i) < 4 ? rc_cpu.r[(i) & 3] : *(const unsigned *)(uintptr_t)(rc_cpu.r[13] + 4u * ((i) - 4)))
#define RC_W32(a, v) (*(unsigned *)(uintptr_t)(a) = (v))

static inline float rc_u2f(unsigned u) { float f; memcpy(&f, &u, 4); return f; }
static inline unsigned rc_f2u(float f) { unsigned u; memcpy(&u, &f, 4); return u; }
static inline double rc_u2d(unsigned lo, unsigned hi) { unsigned long long u = (unsigned long long)hi << 32 | lo; double d; memcpy(&d, &u, 8); return d; }
static inline unsigned long long rc_d2u(double d) { unsigned long long u; memcpy(&u, &d, 8); return u; }

#endif
