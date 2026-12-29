/* Freestanding C++ initialization for application targets that use C++.
   No heap, scheduler, libc startup, or automatic hardware initialization. */
typedef void (*init_fn)(void);
extern init_fn __preinit_array_start[],__preinit_array_end[];
extern init_fn __init_array_start[],__init_array_end[];
extern init_fn __fini_array_start[],__fini_array_end[];
extern void __cxa_finalize(void *) __attribute__((weak));
void papaya_runtime_init(void)
{
    for(init_fn *p=__preinit_array_start;p<__preinit_array_end;++p)(*p)();
    for(init_fn *p=__init_array_start;p<__init_array_end;++p)(*p)();
}
void papaya_runtime_fini(void)
{
    if(__cxa_finalize)__cxa_finalize(0);
    for(init_fn *p=__fini_array_end;p>__fini_array_start;)(*--p)();
}
