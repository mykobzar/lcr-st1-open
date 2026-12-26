/* Text without printf. */
#ifndef FMT_H
#define FMT_H
#include <stdint.h>
typedef struct { char *p; uint32_t n, cap; } out_t;
void out_init(out_t *o, char *buf, uint32_t cap);   /* always ends with a zero byte */
void out_char(out_t *o, char c);
void out_str(out_t *o, const char *s);
void out_int(out_t *o, int64_t v);
void out_hex(out_t *o, uint32_t v, int digits);
void out_flt(out_t *o, float v);                     /* 7 significant digits, 1.234567e-5; nan, inf */
void out_kv(out_t *o, const char *key, int64_t v);  /* " key=v" */
#endif
