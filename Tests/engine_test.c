/* Tests for Source/engine.h. Prints one line per check; returns the number of failures. */
#include "../Source/engine.h"
#include <stdio.h>
#include <stdlib.h>

#define PI 3.14159265358979323846
#define MAXN 400000
static float L[MAXN], R[MAXN], L2[MAXN], R2[MAXN];
static SmEngine e, e2;
static int fails;
static unsigned int rng = 1;

static void check(const char* name, int ok, double got)
{
    printf("%s  %-58s %.4f\n", ok ? "pass" : "FAIL", name, got);
    if (! ok) ++fails;
}
static double db(double x) { return 20.0 * log10(x + 1e-12); }
static double rnd(void) { rng = rng * 1664525u + 1013904223u; return (double) rng / 2147483648.0 - 1.0; }
static SmParams zeros(void)
{
    SmParams p = sm_defaults();
    p.room = p.tone = p.level = p.warmth = p.air = p.deess = 0.0;
    return p;
}
/* rmsDb is true RMS; a sine peaks 3 dB higher */
static void sine(int from, int to, double f, double fs, double rmsDb)
{
    double a = pow(10.0, rmsDb / 20.0) * sqrt(2.0); int i;
    for (i = from; i < to; ++i) L[i] = R[i] = (float) (a * sin(2.0 * PI * f * i / fs));
}
static void noise(int n, double rmsDb)
{
    double a = pow(10.0, rmsDb / 20.0) * sqrt(3.0); int i;
    for (i = 0; i < n; ++i) { L[i] = (float) (a * rnd()); R[i] = (float) (a * rnd()); }
}
static double rms(const float* x, int from, int to)
{
    double s = 0; int i;
    for (i = from; i < to; ++i) s += (double) x[i] * x[i];
    return db(sqrt(s / (to - from)));
}
static double maxStep(int from, int to)
{
    double m = 0; int i;
    for (i = from + 1; i < to; ++i) if (fabs((double) L[i] - L[i-1]) > m) m = fabs((double) L[i] - L[i-1]);
    return m;
}
static void run(SmParams p, double fs, int n)
{
    sm_prepare(&e, fs); sm_set(&e, p); sm_process(&e, L, R, n);
}
static double toneGain(SmParams p, double f, double fs, double level)
{
    int n = (int) fs; double in;
    sine(0, n, f, fs, level); in = rms(L, n / 2, n);
    run(p, fs, n);
    return rms(L, n / 2, n) - in;
}
/* analog design curve: low shelf, two bells, and the 80 Hz high-pass */
static double mag2(double nr, double ni, double dr, double di) { return (nr*nr + ni*ni) / (dr*dr + di*di); }
static double designDb(double f, double k)
{
    double A, w, r = 1.0, q = sqrt(2.0);
    w = f / 160.0; A = pow(10.0, 2.0 * k / 40.0);
    r *= A * A * mag2(A - w*w, sqrt(A) * q * w, 1 - A*w*w, sqrt(A) * q * w);
    w = f / 320.0; A = pow(10.0, -3.0 * k / 40.0);
    r *= mag2(1 - w*w, w * A, 1 - w*w, w / A);
    w = f / 4000.0; A = pow(10.0, 1.5 * k / 40.0);
    r *= mag2(1 - w*w, w * A / 0.8, 1 - w*w, w / A / 0.8);
    w = f / 80.0; r *= mag2(-w*w, 0, 1 - w*w, q * w);
    return 10.0 * log10(r);
}

int engine_tests(void)
{
    static const double fr[] = { 60, 100, 160, 320, 600, 1000, 2500, 4000, 8000, 16000 };
    static const double rates[] = { 44100, 48000, 96000 };
    SmParams p; double w, g, a, b, m; int i, j, n;
    fails = 0; rng = 1;

    p = zeros(); w = 0;
    for (j = 0; j < 3; ++j) for (i = 0; i < 10; ++i) if (fr[i] >= 200) {
        g = fabs(toneGain(p, fr[i], rates[j], -20)); if (g > w) w = g; }
    check("T1 all off is flat, worst dB", w < 0.2, w);

    p = zeros(); p.tone = 0.7; w = 0;
    for (j = 0; j < 3; ++j) for (i = 0; i < 10; ++i) {
        g = fabs(toneGain(p, fr[i], rates[j], -30) - designDb(fr[i], 0.7)); if (g > w) w = g; }
    check("T2 tone curve vs design, worst dB", w < 0.5, w);

    p = zeros(); p.room = sm_defaults().room; n = 96000;
    noise(n, -60); a = rms(L, 48000, n); run(p, 48000, n); g = rms(L, 48000, n) - a;
    check("T3 room: -60 dBFS noise change dB (<= -6)", g <= -6, g);
    g = toneGain(p, 1000, 48000, -20); check("T3 room: -20 dBFS voice change dB", fabs(g) < 0.5, g);
    g = toneGain(p, 1000, 48000, -40); check("T3 room: -40 dBFS quiet voice change dB", fabs(g) < 1.0, g);

    noise(n, -60); a = rms(L, 48000, n); run(sm_defaults(), 48000, n); g = rms(L, 48000, n) - a;
    check("T4 defaults: room noise change dB (<= 0)", g <= 0, g);

    p = zeros(); p.level = 0.5; n = 288000;
    sine(0, 144000, 1000, 48000, -30); sine(144000, n, 1000, 48000, -10);
    run(p, 48000, n); g = 20.0 - (rms(L, 240000, n) - rms(L, 96000, 144000));
    check("T5 level: 20 dB step shrinks by dB (>= 6)", g >= 6, g);

    p = zeros(); p.deess = 0.4;
    g = toneGain(p, 8000, 48000, -12); check("T6 de-ess: 8 kHz change dB (<= -3)", g <= -3, g);
    g = toneGain(p, 1000, 48000, -12); check("T6 de-ess: 1 kHz change dB", fabs(g) < 0.3, g);

    w = 0; m = pow(10.0, -1.0 / 20.0);
    for (j = 0; j < 3; ++j) {
        p = sm_defaults(); p.inDb = 24; p.outDb = 12;
        if (j == 1) { p.air = p.warmth = p.level = p.tone = 1; }
        if (j == 2) { p = zeros(); p.inDb = 24; p.outDb = 12; }
        n = 48000; for (i = 0; i < n; ++i) { L[i] = (float) rnd(); R[i] = (float) rnd(); }
        run(p, 48000, n);
        for (i = 0; i < n; ++i) { if (fabs(L[i]) > w) w = fabs(L[i]); if (fabs(R[i]) > w) w = fabs(R[i]); }
    }
    check("T7 loudest output sample dBFS (<= -1)", w <= m + 1e-6, db(w));

    n = 96000; sine(0, n, 1000, 48000, -20);
    { float zero = 0.0f; L[1000] = zero / zero; R[1001] = 1.0f / zero; L[1002] = -1.0f / zero; }
    run(sm_defaults(), 48000, n);
    for (i = 0, j = 1; i < n; ++i) if (! (fabs(L[i]) < 2) || ! (fabs(R[i]) < 2)) j = 0;
    check("T8 bad input: output stays finite", j, j);
    g = rms(L, 72000, n); check("T8 bad input: signal recovers dBFS", g > -30, g);
    for (i = 0; i < n; ++i) L[i] = R[i] = 0; run(sm_defaults(), 48000, n);
    for (i = 0, w = 0; i < n; ++i) if (fabs(L[i]) > w) w = fabs(L[i]);
    check("T8 silence in, silence out", w == 0, w);

    n = 48000; noise(n, -20); for (i = 0; i < n; ++i) { L2[i] = L[i]; R2[i] = R[i]; }
    run(sm_defaults(), 48000, n);
    sm_prepare(&e2, 48000); sm_set(&e2, sm_defaults());
    for (i = 0, j = 1; i < n; i += j, j = j % 97 + 1) sm_process(&e2, L2 + i, R2 + i, i + j > n ? n - i : j);
    for (i = 0, w = 0; i < n; ++i) if (fabs(L[i] - L2[i]) > w) w = fabs(L[i] - L2[i]);
    check("T9 block size makes no difference", w < 1e-6, w);

    w = 0;
    for (j = 0; j < 8; ++j) {
        double *k; p = zeros(); n = 96000;
        sine(0, n, 1000, 48000, -20); sm_prepare(&e, 48000); sm_set(&e, p); sm_process(&e, L, R, n / 2);
        k = j == 0 ? &p.room : j == 1 ? &p.tone : j == 2 ? &p.level : j == 3 ? &p.warmth : j == 4 ? &p.air
          : j == 5 ? &p.deess : j == 6 ? &p.inDb : &p.outDb;
        *k = j < 6 ? 1.0 : 12.0;
        sm_set(&e, p); sm_process(&e, L + n / 2, R + n / 2, n / 2);
        a = maxStep(24000, 48000); b = maxStep(84000, n); g = maxStep(47999, 84000) / (a > b ? a : b);
        if (g > w) w = g;
    }
    check("T10 knob jump: step ratio (<= 1.5)", w <= 1.5, w);

    p = sm_defaults(); p.bypass = 1; p.inDb = 12; n = 48000;
    noise(n, -6); for (i = 0; i < n; ++i) L2[i] = L[i];
    run(p, 48000, n); for (i = 24000, w = 0; i < n; ++i) if (fabs(L[i] - L2[i]) > w) w = fabs(L[i] - L2[i]);
    check("T11 bypass is unity", w < 1e-6, w);

    /* a 1 s phrase stops; echo starts 14 dB down and fades (0.45 s RT60) over -58 dBFS room noise */
    n = 96000; w = 0;
    for (i = 0; i < n; ++i) {
        double t = i / 48000.0 - 1.0, voice = pow(10.0, -20 / 20.0) * sqrt(2.0) * sin(2 * PI * 400 * i / 48000.0);
        double room = pow(10.0, -58 / 20.0) * sqrt(3.0) * rnd();
        L[i] = R[i] = L2[i] = (float) (room + (t < 0 ? voice : voice * pow(10.0, (-14 - 60 * t / 0.45) / 20.0)));
    }
    run(sm_defaults(), 48000, n);
    g = rms(L, 24000, 48000) - rms(L2, 24000, 48000);        /* what the voice itself gained */
    for (j = 0, m = 0, w = -99; j < 20; ++j) {               /* 25 ms slices of the half-second gap */
        a = rms(L, 48000 + j * 1200, 49200 + j * 1200) - rms(L2, 48000 + j * 1200, 49200 + j * 1200);
        m += a / 20; if (a > w) w = a;
    }
    check("T13 voice change, for comparison", 1, g);
    check("T13 echo and noise in the gap, average change dB (<= 0)", m <= 0, m);
    check("T13 loudest slice of the gap, change dB (<= 3)", w <= 3, w);
    n = 96000; noise(n, -50); a = rms(L, 48000, n); run(sm_defaults(), 48000, n); g = rms(L, 48000, n) - a;
    check("T14 noisy room (-50 dBFS), change dB (<= 0)", g <= 0, g);

    /* a word that fades 15 dB in 150 ms must not be cut short by Room */
    n = 96000; for (i = 0; i < n; ++i) {
        double t = i / 48000.0 - 1.0;
        L[i] = R[i] = L2[i] = (float) (0.1414 * sin(2 * PI * 400 * i / 48000.0) * (t < 0 ? 1 : pow(10.0, -100 * t / 20.0)));
    }
    p = zeros(); p.room = sm_defaults().room; run(p, 48000, n);
    g = rms(L, 52800, 55200) - rms(L2, 52800, 55200); check("T15 end of a fading word, change dB (>= -1)", g >= -1, g);

    n = 48000; sine(0, n, 1000, 48000, -20); sm_prepare(&e, 48000); sm_set(&e, sm_defaults());
    sm_process(&e, L, 0, n); g = rms(L, 24000, n);
    check("T12 mono works, level dBFS", g > -30 && g < -6, g);

    printf("%d failure(s)\n", fails);
    return fails;
}
#ifndef SM_NO_MAIN
int main(void) { return engine_tests() == 0 ? 0 : 1; }
#endif
