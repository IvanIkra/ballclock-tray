#include <math.h>
#include <stdlib.h>

#include "engine.h"

uint8_t gGx[LED_COUNT], gRow[LED_COUNT];
int16_t gPx[LED_COUNT], gPy[LED_COUNT];
uint8_t gNb[LED_COUNT][6];
uint8_t gRing[LED_COUNT];
uint8_t gRingLen;
uint8_t gSand[LED_COUNT];

int ledAt(int gx, int row) {
    if (gx < 0 || row < 0 || gx >= XY_W || row >= XY_H) return -1;
    return int(kXY[row][gx]) - 1;
}

int ledDiag(int x, int y) {
    if (x < 0 || y < 0 || x >= DIAG_W || y >= DIAG_H) return -1;
    return int(kDiag[y][x]) - 1;
}

void gridBegin() {
    for (int row = 0; row < XY_H; row++)
        for (int gx = 0; gx < XY_W; gx++) {
            const int i = ledAt(gx, row);
            if (i < 0) continue;
            gGx[i] = gx;
            gRow[i] = row;
            gPx[i] = gx * (kPitch / 2);
            gPy[i] = row * kRowPitch;
        }

    static const int8_t dx[6] = {2, 1, -1, -2, -1, 1};
    static const int8_t dy[6] = {0, -1, -1, 0, 1, 1};
    for (int i = 0; i < LED_COUNT; i++)
        for (int d = 0; d < 6; d++) {
            const int n = ledAt(gGx[i] + dx[d], gRow[i] + dy[d]);
            gNb[i][d] = n < 0 ? kNone : n;
        }

    // Edge balls sorted clockwise by angle around the centre, starting at the
    // top middle. The outline is convex, so the angle order is the edge order.
    const float cx = 19 * (kPitch / 2), cy = 3 * kRowPitch;
    float ang[LED_COUNT];
    gRingLen = 0;
    for (int i = 0; i < LED_COUNT; i++) {
        int n = 0;
        for (int d = 0; d < 6; d++) n += gNb[i][d] != kNone;
        if (n == 6) continue;
        // squash x so the long sides do not take all the angle range
        float a = atan2f((gPx[i] - cx) / 3.0f, -(gPy[i] - cy));  // 0 = up, clockwise
        if (a < -0.001f) a += 6.2831853f;
        int k = gRingLen++;
        while (k > 0 && ang[k - 1] > a) {
            ang[k] = ang[k - 1];
            gRing[k] = gRing[k - 1];
            k--;
        }
        ang[k] = a;
        gRing[k] = i;
    }

    // Sand: bottom row first, each row from the middle outwards.
    for (int i = 0; i < LED_COUNT; i++) gSand[i] = i;
    auto key = [](int i) { return (XY_H - 1 - gRow[i]) * 100 + abs(int(gGx[i]) - 19); };
    for (int i = 1; i < LED_COUNT; i++) {
        uint8_t v = gSand[i];
        int j = i;
        while (j > 0 && key(gSand[j - 1]) > key(v)) {
            gSand[j] = gSand[j - 1];
            j--;
        }
        gSand[j] = v;
    }
}
