#include "eseries.h"
static const unsigned char E24[] = { 10, 11, 12, 13, 15, 16, 18, 20, 22, 24, 27, 30, 33, 36, 39, 43, 47, 51, 56, 62, 68, 75, 82, 91, 100 };
float eseries(float v, bool e24)
{
    float x = v, unit = 1, best = 0, dist = 1e9f;   /* v = x * unit, x in 10..100 */
    while (x >= 100) { x /= 10; unit *= 10; }
    while (x < 10) { x *= 10; unit /= 10; }
    for (int i = 0; i < 25; i += e24 ? 1 : 2) {
        float r = x > (float)E24[i] ? x / (float)E24[i] : (float)E24[i] / x;
        if (r < dist) { dist = r; best = (float)E24[i]; }
    }
    return best * unit;
}
