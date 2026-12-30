/*  Studio Mic audio engine. Plain C so the same file runs in the plugin and in Tests/engine_test.c.
    No allocation, no latency. Order: input gain, high-pass, room expander, tone, leveller + compressor,
    warmth, air, de-esser, output gain, limiter. */
#pragma once
#include <math.h>
#include <string.h>

#define SM_PI 3.14159265358979323846
#define SM_CTRL 8                    /* filter coefficients update every 8 samples */
#define SM_CEILING 0.8912509381337456 /* -1 dBFS */

typedef struct { double inDb, room, tone, level, warmth, air, deess, outDb; int bypass; } SmParams; /* amounts 0..1 */
typedef struct { double a1, a2, a3, m0, m1, m2; } SmCoef;
typedef struct { double s1, s2; } SmState;
enum { SM_IN, SM_ROOM, SM_TONE, SM_LEVEL, SM_WARMTH, SM_AIR, SM_DEESS, SM_OUT, SM_WET, SM_KNOBS };
enum { SF_HP, SF_LOW, SF_MUD, SF_PRES, SF_AIR, SF_DEESS, SF_ROOMKEY, SF_DEKEY, SF_WARM, SF_COUNT };

typedef struct
{
    double fs;
    double target[SM_KNOBS], knob[SM_KNOBS], smooth;
    int primed, ctrl;
    SmCoef c[SF_COUNT];
    SmState s[SF_COUNT][2];
    double inGain, outGain, makeup, drive;
    double roomEnv, roomGr, levEnv, levGr, compEnv, deEnv, limGain;
    int roomHold;
    double kFast, kEnvDown, kRoomClose, kLevUp, kLevDown, kCompDown, kLimUp;
    double inPeak, gainReductionDb;  /* meters: caller reads then zeroes */
} SmEngine;

static SmParams sm_defaults(void)
{
    SmParams p = { 0.0, 0.40, 0.70, 0.50, 0.25, 0.35, 0.40, 0.0, 0 };
    return p;
}

static double sm_clamp(double x, double lo, double hi) { return x > lo ? (x < hi ? x : hi) : lo; } /* NaN -> lo */
static double sm_gain(double dB) { return exp(dB * 0.11512925464970229); }
static double sm_powDb(double power) { return 10.0 * log10(power + 1e-20); }
static double sm_pole(double fs, double seconds) { return 1.0 - exp(-1.0 / (fs * seconds)); }

/* Trapezoidal state-variable filter: stays stable while its settings move. */
static void sm_coef(SmCoef* c, double g, double k, double m0, double m1, double m2)
{
    c->a1 = 1.0 / (1.0 + g * (g + k)); c->a2 = g * c->a1; c->a3 = g * c->a2;
    c->m0 = m0; c->m1 = m1; c->m2 = m2;
}
static double sm_warp(const SmEngine* e, double hz) { return tan(SM_PI * sm_clamp(hz, 1.0, 0.45 * e->fs) / e->fs); }
static void sm_highpass(const SmEngine* e, SmCoef* c, double hz) { sm_coef(c, sm_warp(e, hz), sqrt(2.0), 1.0, -sqrt(2.0), -1.0); }
static void sm_lowpass(const SmEngine* e, SmCoef* c, double hz) { sm_coef(c, sm_warp(e, hz), sqrt(2.0), 0.0, 0.0, 1.0); }
static void sm_bell(const SmEngine* e, SmCoef* c, double hz, double q, double dB)
{
    double A = sm_gain(dB * 0.5), k = 1.0 / (q * A);
    sm_coef(c, sm_warp(e, hz), k, 1.0, k * (A * A - 1.0), 0.0);
}
static void sm_lowshelf(const SmEngine* e, SmCoef* c, double hz, double dB)
{
    double A = sm_gain(dB * 0.5), k = sqrt(2.0);
    sm_coef(c, sm_warp(e, hz) / sqrt(A), k, 1.0, k * (A - 1.0), A * A - 1.0);
}
static void sm_highshelf(const SmEngine* e, SmCoef* c, double hz, double dB)
{
    double A = sm_gain(dB * 0.5), k = sqrt(2.0);
    sm_coef(c, sm_warp(e, hz) * sqrt(A), k, A * A, k * (1.0 - A) * A, 1.0 - A * A);
}
static double sm_filter(SmEngine* e, int f, int ch, double x)
{
    const SmCoef* c = &e->c[f]; SmState* s = &e->s[f][ch];
    double v3 = x - s->s2;
    double v1 = c->a1 * s->s1 + c->a2 * v3;
    double v2 = s->s2 + c->a2 * s->s1 + c->a3 * v3;
    s->s1 = 2.0 * v1 - s->s1; s->s2 = 2.0 * v2 - s->s2;
    if (fabs(s->s1) < 1e-15) s->s1 = 0.0;    /* no denormals */
    if (fabs(s->s2) < 1e-15) s->s2 = 0.0;
    return c->m0 * x + c->m1 * v1 + c->m2 * v2;
}

static void sm_prepare(SmEngine* e, double fs)
{
    memset(e, 0, sizeof(SmEngine));
    e->fs = sm_clamp(fs, 8000.0, 768000.0);
    e->smooth = sm_pole(e->fs, 0.020);
    e->limGain = 1.0;
    e->kFast = sm_pole(e->fs, 0.001);
    e->kEnvDown = sm_pole(e->fs, 0.030);
    e->kRoomClose = sm_pole(e->fs, 0.100);
    e->kLevUp = sm_pole(e->fs, 0.020);
    e->kLevDown = sm_pole(e->fs, 0.300);
    e->kCompDown = sm_pole(e->fs, 0.080);
    e->kLimUp = sm_pole(e->fs, 0.060);
    sm_highpass(e, &e->c[SF_HP], 80.0);
    sm_highpass(e, &e->c[SF_ROOMKEY], 150.0);
    sm_highpass(e, &e->c[SF_DEKEY], 5500.0);
    sm_lowpass(e, &e->c[SF_WARM], 4000.0);
}

static void sm_set(SmEngine* e, SmParams p)
{
    e->target[SM_IN] = sm_clamp(p.inDb, -24.0, 24.0);
    e->target[SM_ROOM] = sm_clamp(p.room, 0.0, 1.0);
    e->target[SM_TONE] = sm_clamp(p.tone, 0.0, 1.0);
    e->target[SM_LEVEL] = sm_clamp(p.level, 0.0, 1.0);
    e->target[SM_WARMTH] = sm_clamp(p.warmth, 0.0, 1.0);
    e->target[SM_AIR] = sm_clamp(p.air, 0.0, 1.0);
    e->target[SM_DEESS] = sm_clamp(p.deess, 0.0, 1.0);
    e->target[SM_OUT] = sm_clamp(p.outDb, -24.0, 12.0);
    e->target[SM_WET] = p.bypass ? 0.0 : 1.0;
    if (! e->primed) { memcpy(e->knob, e->target, sizeof(e->knob)); e->primed = 1; }
}

static void sm_control(SmEngine* e)
{
    const double* k = e->knob; double de;
    e->inGain = sm_gain(k[SM_IN]);
    e->outGain = sm_gain(k[SM_OUT]);
    e->makeup = sm_gain(9.0 * k[SM_LEVEL]);
    e->drive = 1.0 + 4.0 * k[SM_WARMTH];
    sm_lowshelf(e, &e->c[SF_LOW], 160.0, 2.0 * k[SM_TONE]);
    sm_bell(e, &e->c[SF_MUD], 320.0, 1.0, -3.0 * k[SM_TONE]);
    sm_bell(e, &e->c[SF_PRES], 4000.0, 0.8, 1.5 * k[SM_TONE]);
    sm_highshelf(e, &e->c[SF_AIR], 11000.0, 6.0 * k[SM_AIR]);
    /* de-esser: a high shelf that dips when the band above 5.5 kHz gets loud */
    de = 0.6 * (sm_powDb(e->deEnv) + 16.0 + 20.0 * k[SM_DEESS]);
    sm_highshelf(e, &e->c[SF_DEESS], 5500.0, -sm_clamp(de, 0.0, 14.0 * k[SM_DEESS]));
}

/* r may be null for mono */
static void sm_process(SmEngine* e, float* l, float* r, int n)
{
    int i, ch, chans = r ? 2 : 1;
    for (i = 0; i < n; ++i)
    {
        double dry[2], x[2], p, q, cut, over, g; int gap;
        for (ch = 0; ch < SM_KNOBS; ++ch)
        {
            e->knob[ch] += e->smooth * (e->target[ch] - e->knob[ch]);
            if (fabs(e->target[ch] - e->knob[ch]) < 1e-9) e->knob[ch] = e->target[ch];
        }
        if (e->ctrl == 0) sm_control(e);
        if (++e->ctrl == SM_CTRL) e->ctrl = 0;

        dry[0] = l[i]; dry[1] = r ? r[i] : 0.0;
        for (p = 0.0, q = 0.0, ch = 0; ch < chans; ++ch)
        {
            if (! (fabs(dry[ch]) < 1e6)) dry[ch] = 0.0;         /* NaN, Inf or nonsense */
            x[ch] = sm_clamp(dry[ch], -16.0, 16.0) * e->inGain;
            if (fabs(x[ch]) > e->inPeak) e->inPeak = fabs(x[ch]);
            x[ch] = sm_filter(e, SF_HP, ch, x[ch]);
            g = sm_filter(e, SF_ROOMKEY, ch, x[ch]);
            if (g * g > p) p = g * g;
        }

        /* room: turn the gaps down; opens fast, holds, closes slowly */
        e->roomEnv += (p > e->roomEnv ? e->kFast : e->kEnvDown) * (p - e->roomEnv);
        cut = 18.0 * sqrt(e->knob[SM_ROOM]);
        over = (-52.0 + 30.0 * e->knob[SM_ROOM] - sm_powDb(e->roomEnv)) * 2.0;
        gap = over > 0.0;
        cut = sm_clamp(over, 0.0, cut);
        if (cut < e->roomGr) { e->roomGr += e->kFast * (cut - e->roomGr); e->roomHold = (int) (0.060 * e->fs); }
        else if (e->roomHold > 0) --e->roomHold;
        else e->roomGr += e->kRoomClose * (cut - e->roomGr);
        g = sm_gain(-e->roomGr);
        for (p = 0.0, ch = 0; ch < chans; ++ch)
        {
            x[ch] *= g;
            x[ch] = sm_filter(e, SF_LOW, ch, x[ch]);
            x[ch] = sm_filter(e, SF_MUD, ch, x[ch]);
            x[ch] = sm_filter(e, SF_PRES, ch, x[ch]);
            if (x[ch] * x[ch] > p) p = x[ch] * x[ch];
        }

        /* level: slow leveller, then fast peak control */
        e->levEnv += e->kLevUp * (p - e->levEnv);
        g = sm_clamp(1.6 * e->knob[SM_LEVEL], 0.0, 1.0);        /* full ratio from about 60 % up */
        over = sm_clamp(sm_powDb(e->levEnv) + 20.0 + 20.0 * e->knob[SM_LEVEL], 0.0, 40.0) * 0.6 * g;
        if (over > e->levGr) e->levGr += e->kLevUp * (over - e->levGr);
        else if (! gap) e->levGr += e->kLevDown * (over - e->levGr);   /* do not turn gaps back up */
        p *= sm_gain(-2.0 * e->levGr);
        e->compEnv += (p > e->compEnv ? e->kFast : e->kCompDown) * (p - e->compEnv);
        over = sm_clamp(sm_powDb(e->compEnv) + 14.0, 0.0, 40.0) * 0.75 * g;
        if (e->levGr + over > e->gainReductionDb) e->gainReductionDb = e->levGr + over;
        g = sm_gain(-(e->levGr + over)) * e->makeup;

        for (p = 0.0, ch = 0; ch < chans; ++ch)
        {
            double low, wet = sm_clamp(4.0 * e->knob[SM_WARMTH], 0.0, 1.0);
            x[ch] *= g;
            low = sm_filter(e, SF_WARM, ch, x[ch]);
            x[ch] += wet * (tanh(e->drive * low) / e->drive - low);
            x[ch] = sm_filter(e, SF_AIR, ch, x[ch]);
            q = sm_filter(e, SF_DEKEY, ch, x[ch]);
            if (q * q > p) p = q * q;
        }
        e->deEnv += (p > e->deEnv ? e->kFast : e->kEnvDown) * (p - e->deEnv);

        for (p = 0.0, ch = 0; ch < chans; ++ch)
        {
            x[ch] = sm_filter(e, SF_DEESS, ch, x[ch]) * e->outGain;
            if (fabs(x[ch]) > p) p = fabs(x[ch]);
        }
        /* limiter: drops at once, recovers in 60 ms */
        e->limGain += e->kLimUp * (1.0 - e->limGain);
        if (p * e->limGain > SM_CEILING) e->limGain = SM_CEILING / p;

        for (ch = 0; ch < chans; ++ch)
        {
            double wet = x[ch] * e->limGain, y = dry[ch] + e->knob[SM_WET] * (wet - dry[ch]);
            if (ch == 0) l[i] = (float) y; else r[i] = (float) y;
        }
    }
}
