/* PoC no-op setjmp shim for wasm32-wasi.
   Only the cairo *-scan-converter / tessellation paths use setjmp, and those
   are NOT exercised by occupancy_grid_node (image surface + paint/composite only).
   Defining them as no-ops lets those translation units compile; if ever called
   at runtime it traps loudly rather than silently corrupting. */
#ifndef _WASI_NOOP_SETJMP_H
#define _WASI_NOOP_SETJMP_H
typedef int jmp_buf[1];
typedef int sigjmp_buf[1];
static inline int  setjmp(jmp_buf env){ (void)env; return 0; }
static inline int  _setjmp(jmp_buf env){ (void)env; return 0; }
static inline int  sigsetjmp(sigjmp_buf env, int s){ (void)env; (void)s; return 0; }
__attribute__((noreturn)) static inline void longjmp(jmp_buf env, int v){ (void)env; (void)v; __builtin_trap(); }
__attribute__((noreturn)) static inline void _longjmp(jmp_buf env, int v){ (void)env; (void)v; __builtin_trap(); }
__attribute__((noreturn)) static inline void siglongjmp(sigjmp_buf env, int v){ (void)env; (void)v; __builtin_trap(); }
#endif
