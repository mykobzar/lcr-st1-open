#include "fmt.h"
void out_init(out_t *o, char *buf, uint32_t cap) { o->p = buf; o->n = 0; o->cap = cap; buf[0] = 0; }
void out_char(out_t *o, char c) { if (o->n + 1 < o->cap) { o->p[o->n++] = c; o->p[o->n] = 0; } }
void out_str(out_t *o, const char *s) { while (*s) out_char(o, *s++); }
void out_int(out_t *o, int64_t v)
{
    char t[20];
    int n = 0;
    uint64_t u = v < 0 ? 0 - (uint64_t)v : (uint64_t)v;
    if (v < 0) out_char(o, '-');
    do t[n++] = (char)('0' + u % 10); while (u /= 10);
    while (n) out_char(o, t[--n]);
}
void out_hex(out_t *o, uint32_t v, int digits) { while (digits--) out_char(o, "0123456789abcdef"[v >> 4 * digits & 15]); }
void out_kv(out_t *o, const char *key, int64_t v) { out_char(o, ' '); out_str(o, key); out_char(o, '='); out_int(o, v); }
void out_flt(out_t *o, float v)
{
    int e = 0;
    if (v != v) { out_str(o, "nan"); return; }
    if (v < 0) { out_char(o, '-'); v = -v; }
    if (v > 3.4e38f) { out_str(o, "inf"); return; }
    if (v < 1e-37f) { out_char(o, '0'); return; }
    double d = (double)v;                           /* powers of ten in double: no digit is lost */
    while (d >= 9.9999995) { d /= 10; e++; }
    while (d < 0.99999995) { d *= 10; e--; }
    uint32_t n = (uint32_t)(d * 1e6 + 0.5);
    out_int(o, n / 1000000); out_char(o, '.');
    for (uint32_t k = 100000; k; k /= 10) out_char(o, (char)('0' + n / k % 10));
    out_char(o, 'e'); out_int(o, e);
}
