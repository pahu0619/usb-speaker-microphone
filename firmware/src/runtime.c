/* SPDX-License-Identifier: MIT */
#include <stddef.h>

void *memset(void *p,int v,size_t n) {
  unsigned char *s=p; while(n--) *s++=(unsigned char)v; return p;
}

void *memcpy(void *d,const void *s,size_t n) {
  unsigned char *out=d; const unsigned char *in=s;
  while(n--) *out++=*in++;
  return d;
}

void *memmove(void *d,const void *s,size_t n) {
  unsigned char *out=d; const unsigned char *in=s;
  if((size_t)out<(size_t)in) while(n--) *out++=*in++;
  else {out+=n; in+=n; while(n--) *--out=*--in;}
  return d;
}

int memcmp(const void *a,const void *b,size_t n) {
  const unsigned char *x=a,*y=b;
  while(n--) {if(*x!=*y) return *x-*y; ++x; ++y;} return 0;
}

size_t strlen(const char *p) {size_t n=0;while(p[n])++n;return n;}

void __libc_init_array(void) {}
