/* Optional freestanding destructor registry. Pulled from the archive only
   when an application registers a destructor. No heap or thread runtime. */
#include <stddef.h>
#include <stdbool.h>
#ifndef PAPAYA_ATEXIT_CAPACITY
#define PAPAYA_ATEXIT_CAPACITY 16
#endif
typedef struct {
    union {void (*object)(void *);void (*plain)(void);} fn;
    void *arg,*dso;
    bool plain,active;
} entry_t;
static entry_t entries[PAPAYA_ATEXIT_CAPACITY];
static unsigned used;
__attribute__((weak)) void *__dso_handle=&__dso_handle;
static entry_t *reserve(void)
{
    /* Reuse trailing consumed entries, preserving LIFO registration order. */
    while(used&&!entries[used-1u].active)--used;
    return used<PAPAYA_ATEXIT_CAPACITY?&entries[used++]:0;
}
__attribute__((weak)) int __cxa_atexit(void (*fn)(void *),void *arg,void *dso)
{
    if(!fn)return -1;
    entry_t *e=reserve();if(!e)return -1;
    e->fn.object=fn;e->arg=arg;e->dso=dso;e->plain=false;e->active=true;
    return 0;
}
__attribute__((weak)) int __aeabi_atexit(void *arg,void (*fn)(void *),void *dso)
{return __cxa_atexit(fn,arg,dso);}
__attribute__((weak)) int atexit(void (*fn)(void))
{
    if(!fn)return -1;
    entry_t *e=reserve();if(!e)return -1;
    e->fn.plain=fn;e->arg=0;e->dso=0;e->plain=true;e->active=true;
    return 0;
}
__attribute__((weak)) void __cxa_finalize(void *dso)
{
    /* Mark inactive before invoking: recursive finalize cannot repeat it.
       Restart from the top to include registrations during destruction. */
    for(;;){
        unsigned i=used;
        while(i&&(!entries[i-1u].active||(dso&&entries[i-1u].dso!=dso)))--i;
        if(!i)break;
        entry_t e=entries[i-1u];entries[i-1u].active=false;
        if(e.plain)e.fn.plain();else e.fn.object(e.arg);
    }
    while(used&&!entries[used-1u].active)--used;
}
__attribute__((weak,noreturn)) void __cxa_pure_virtual(void)
{__builtin_trap();for(;;){}}
