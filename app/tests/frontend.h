/* The analog part of the instrument, simulated.  Typical values, rounded. */
#ifndef FRONTEND_H
#define FRONTEND_H
#include <complex.h>
#include <stdint.h>
#include <stdbool.h>
typedef double complex (*part_fn)(double hz, void *u);
typedef struct {
    double ro[2], rf[2], cf_[2], zs_r, zs_l, co, noise, hum; double complex g[8]; double chan_db;  /* output resistance, feedback R and C, jaws, stray, noise scale, I/V channel difference */
} unit_t;
extern unit_t unit;
extern double unit_part_r, unit_part_l, unit_part_c;        /* series R L and C (0 = none) of the part; r < 0 = open jaws */
void frontend_random(unsigned seed);
void frontend_run(void);                                    /* one half of the buffer passes */
double complex part_z(double hz);
#endif
