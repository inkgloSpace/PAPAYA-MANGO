#include <stddef.h>
#include <stdint.h>
__attribute__((weak)) void *memcpy(void *dst,const void *src,size_t n)
{
    uint8_t *d=dst;const uint8_t *s=src;
    for(size_t i=0;i<n;++i)d[i]=s[i];
    return dst;
}
__attribute__((weak)) void *memmove(void *dst,const void *src,size_t n)
{
    uint8_t *d=dst;const uint8_t *s=src;
    if((uintptr_t)d>(uintptr_t)s&&(uintptr_t)d-(uintptr_t)s<n){
        while(n){--n;d[n]=s[n];}
    }else for(size_t i=0;i<n;++i)d[i]=s[i];
    return dst;
}
__attribute__((weak)) void *memset(void *dst,int value,size_t n)
{
    uint8_t *d=dst;
    for(size_t i=0;i<n;++i)d[i]=(uint8_t)value;
    return dst;
}
__attribute__((weak)) int memcmp(const void *a,const void *b,size_t n)
{
    const uint8_t *p=a,*q=b;
    for(size_t i=0;i<n;++i)if(p[i]!=q[i])return (int)p[i]-(int)q[i];
    return 0;
}
/* ARM EABI aliases use their specified argument order, not libc memset order. */
__attribute__((weak)) void __aeabi_memcpy(void *d,const void *s,size_t n){(void)memcpy(d,s,n);}
__attribute__((weak)) void __aeabi_memcpy4(void *d,const void *s,size_t n){(void)memcpy(d,s,n);}
__attribute__((weak)) void __aeabi_memcpy8(void *d,const void *s,size_t n){(void)memcpy(d,s,n);}
__attribute__((weak)) void __aeabi_memmove(void *d,const void *s,size_t n){(void)memmove(d,s,n);}
__attribute__((weak)) void __aeabi_memmove4(void *d,const void *s,size_t n){(void)memmove(d,s,n);}
__attribute__((weak)) void __aeabi_memmove8(void *d,const void *s,size_t n){(void)memmove(d,s,n);}
__attribute__((weak)) void __aeabi_memset(void *d,size_t n,int v){(void)memset(d,v,n);}
__attribute__((weak)) void __aeabi_memset4(void *d,size_t n,int v){(void)memset(d,v,n);}
__attribute__((weak)) void __aeabi_memset8(void *d,size_t n,int v){(void)memset(d,v,n);}
__attribute__((weak)) void __aeabi_memclr(void *d,size_t n){(void)memset(d,0,n);}
__attribute__((weak)) void __aeabi_memclr4(void *d,size_t n){(void)memset(d,0,n);}
__attribute__((weak)) void __aeabi_memclr8(void *d,size_t n){(void)memset(d,0,n);}
