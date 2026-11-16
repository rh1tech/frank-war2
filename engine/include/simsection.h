/* frank-war2 engine: the engine's state in sections of its own.
 * The Mac build forces this into every engine/sim and engine/data file but archive.c; the
 * board's linker script gathers the same objects'.data and.bss instead. */
#if defined(__clang__) && defined(__APPLE__)
#pragma clang section bss = "__DATA,__w2bss" data = "__DATA,__w2data"
#endif
