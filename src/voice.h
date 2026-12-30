#pragma once
#include <stdint.h>

/* A mono synth voice. Call from the audio thread. The gate is in samples.
   Both filter coefficients and tone controls update at 1/16 sample rate. */
typedef struct {
    float dt, step, pitch, phase, polarity;
    float aux, side;
    float level, envelope, pluck, velocity, decay_rate;
    float color, damp, gain, color_goal, damp_goal, gain_goal;
    float a1, a2, a3, bp, lp;
    int gate, tick, shape;
} FluxVoice;

static inline float flux_sat(float x)
{
    if (x >= 1.5f) return 1.0f;
    if (x <= -1.5f) return -1.0f;
    return x * (1.0f - 0.148148148f * x * x);
}

static inline void flux_tone(FluxVoice *v, int cutoff, int resonance, int decay, int drive)
{
    float c = cutoff * 0.01f, r = resonance * 0.01f, d = decay * 0.01f;
    v->color_goal = c * c;
    v->damp_goal = 0.13f + 1.29f * (1.0f - r) * (1.0f - 0.5f * r);
    v->gain_goal = 1.0f + drive * 0.027f;
    v->decay_rate = v->dt / (0.015f + 0.36f * d * d);
}

static inline void flux_init(FluxVoice *v, int sampleRate)
{
    FluxVoice blank = {0};
    *v = blank;
    v->dt = 1.0f / (float)sampleRate;
    v->polarity = 1.0f;
    flux_tone(v, 45, 50, 52, 38);
}

static inline void flux_trigger(FluxVoice *v, int midi, int accent, int slide, int gateFrames)
{
    static const float hz[12] = {
        32.703196f, 34.647829f, 36.708096f, 38.890873f, 41.203445f, 43.653529f,
        46.249303f, 48.999429f, 51.913087f, 55.0f, 58.270470f, 61.735413f
    };
    int n = midi < 24 ? 0 : midi > 72 ? 48 : midi - 24;
    v->pitch = hz[n % 12] * (1 << (n / 12)) * v->dt;
    if (!slide || v->step == 0.0f) v->step = v->pitch;
    if (v->level == 0.0f) {
        v->phase = 0.25f;
        v->aux = 0.125f;
        v->side = 0.375f;
        v->polarity = 1.0f;
        v->color = v->color_goal;
        v->damp = v->damp_goal;
        v->gain = v->gain_goal;
    }
    v->gate = gateFrames > 0 ? gateFrames : 0;
    v->velocity = accent ? 1.0f : 0.76f;
    v->envelope = 1.0f;
    /* A slide from a sounding note opens the filter less than a fresh attack. */
    if (slide && v->level > 0.08f && !accent)
        v->pluck += (1.0f - v->pluck) * 0.28f;
    else
        v->pluck = accent ? 1.32f : 1.0f;
    v->tick = 0;
}

/* Two additional phases share the note, glide and envelopes. Advance them
   only when needed. All increments are positive and smaller than one. */
static inline float flux_phase_advance(float *phase, float step)
{
    float p = *phase;
    *phase += step;
    if (*phase >= 1.0f) *phase -= 1.0f;
    return p;
}

/* Parabolic sine approximation in phase with the rising saw's fundamental. */
static inline float flux_round_wave(float p)
{
    float t, y;
    p -= (int)p;
    t = p < 0.5f ? 2.0f*p : 2.0f*p-2.0f;
    y = -4.0f*t*(1.0f - (t < 0.0f ? -t : t));
    return y * (0.775f + 0.225f * (y < 0.0f ? -y : y));
}

static inline float flux_blep_saw(float p, float step)
{
    float saw = 2.0f*p - 1.0f;
    if (p < step) {
        float t = 1.0f - p/step;
        saw += t*t;
    } else if (p > 1.0f-step) {
        float t = 1.0f + (p-1.0f)/step;
        saw -= t*t;
    }
    return saw;
}

static inline float flux_character(FluxVoice *v, float p, float saw)
{
    const float step = v->step, pluck = v->pluck;
    float a, b, sub;
    switch (v->shape) {
    case 6: /* Bell: two inharmonic partials decay into a round fundamental. */
        a = flux_phase_advance(&v->aux, step*2.714f);
        return 0.52f*flux_round_wave(p) + 0.31f*v->envelope*flux_round_wave(a)
             + 0.16f*pluck*flux_round_wave(2*a);
    case 7: /* String pluck */
        return 0.47f*saw + 0.25f*flux_round_wave(p)
             + pluck*(0.27f*flux_round_wave(3*p) + 0.13f*flux_round_wave(5*p));
    case 8: /* Organ drawbars */
        return 0.49f*flux_round_wave(p) + 0.25f*flux_round_wave(2*p)
             + 0.16f*flux_round_wave(3*p) + 0.11f*flux_round_wave(4*p);
    case 9: /* Pulse width moves with the envelope and a slow oscillator. */
        a = flux_phase_advance(&v->aux, 0.73f*v->dt);
        b = p + 0.26f + 0.15f*pluck + 0.08f*flux_round_wave(a);
        if (b >= 1.0f) b -= 1.0f;
        return 0.57f*(saw-flux_blep_saw(b,step)) + 0.15f*flux_round_wave(p);
    case 10: /* Detuned saw strings */
    case 12: /* Hoover: wider pitch spread and a downward attack sweep */
        a = step*(v->shape == 10 ? 1.0065f : 1.025f+0.095f*pluck);
        b = step*(v->shape == 10 ? 0.9930f : 0.986f+0.071f*pluck);
        a = flux_blep_saw(flux_phase_advance(&v->aux,a),a);
        b = flux_blep_saw(flux_phase_advance(&v->side,b),b);
        return 0.40f*saw + 0.29f*(a+b)
             + (v->shape == 12 ? 0.21f*v->polarity*(2*p-1) : 0.0f);
    case 11: /* Warm pad */
        a = flux_phase_advance(&v->aux, step*0.9966f);
        b = step*1.004f;
        return 0.46f*flux_round_wave(p) + 0.32f*flux_round_wave(a)
             + 0.22f*flux_blep_saw(flux_phase_advance(&v->side,b),b);
    case 13: /* Odd harmonics give the reed its bite. */
        return 0.48f*flux_round_wave(p) + 0.27f*flux_round_wave(3*p)
             + 0.15f*flux_round_wave(5*p) + 0.10f*saw;
    case 14: /* Rounded sub */
    case 15: /* Rumble: a falling second sub under the driven saw */
        sub = v->polarity * (2*p-1);
        sub *= 1.5f - 0.5f*sub*sub;
        if (v->shape == 14) return 0.65f*sub + 0.35f*flux_round_wave(p);
        a = flux_phase_advance(&v->aux, step*(0.495f+0.26f*pluck));
        return 0.42f*sub + 0.30f*flux_round_wave(a) + 0.32f*saw;
    case 16: /* Brass */
        a = step*1.0065f;
        return 0.51f*saw + 0.22f*flux_blep_saw(flux_phase_advance(&v->aux,a),a)
             + 0.20f*flux_round_wave(p) + 0.12f*flux_round_wave(2*p);
    default: /* 17: hollow choir, with two closely spaced third harmonics */
        a = flux_phase_advance(&v->aux, step*2.985f);
        b = flux_phase_advance(&v->side, step*3.015f);
        return 0.50f*flux_round_wave(p) + 0.19f*(flux_round_wave(a)+flux_round_wave(b))
             + 0.12f*flux_round_wave(5*p);
    }
}

static inline float flux_sample(FluxVoice *v)
{
    float p, saw, t, osc, delta, band, low, target;
    if (!v->gate && v->level < 0.00001f) {
        v->level = v->lp = v->bp = 0.0f;
        return 0.0f;
    }
    v->step += (v->pitch - v->step) * (74.0f * v->dt);
    p = v->phase;
    saw = 2.0f * p - 1.0f;
    /* Half-rate triangle and a parabolic approximation of the fundamental. */
    t = p < 0.5f ? 2.0f * p : 2.0f * p - 2.0f;
    osc = 0.21f * saw * v->polarity - 1.12f * t * (1.0f - (t < 0.0f ? -t : t));
    saw = flux_blep_saw(p,v->step);
    if (v->shape >= 6) osc = flux_character(v,p,saw);
    else if (v->shape == 1 || v->shape == 2) {
        float q = p + 0.5f, extra;
        if (q >= 1.0f) q -= 1.0f;
        extra = flux_blep_saw(q,v->step);
        if (v->shape == 1) osc = osc + 0.38f*(saw-extra);
        else osc = 0.54f*saw + 0.44f*(saw+extra);
    } else if (v->shape == 3) osc = 1.65f*osc;
    else if (v->shape == 4) osc = 0.62f*saw + 0.30f*v->polarity;
    else if (v->shape == 5) osc = 0.86f*saw;
    else osc += 0.68f*saw;
    v->phase += v->step;
    if (v->phase >= 1.0f) {
        v->phase -= 1.0f;
        v->polarity = -v->polarity;
    }

    /* Trapezoidal state variable filter. Approximate tan(pi*f/fs) below 8 kHz. */
    if (v->tick == 0) {
        float x, x2, g;
        v->color += 0.075f * (v->color_goal - v->color);
        v->damp += 0.075f * (v->damp_goal - v->damp);
        v->gain += 0.075f * (v->gain_goal - v->gain);
        x = 3.14159265f * (0.72f * v->step + v->dt * (58.0f + 1750.0f * v->color
            + (180.0f + 3900.0f * v->color) * v->pluck));
        x2 = x * x;
        g = x * (1.0f + x2 * (0.33333333f + x2 * 0.16f));
        v->a1 = 1.0f / (1.0f + g * (g + v->damp));
        v->a2 = g * v->a1;
        v->a3 = g * v->a2;
    }
    v->tick = (v->tick + 1) & 15;
    delta = osc - v->lp;
    band = v->a1 * v->bp + v->a2 * delta;
    low = v->lp + v->a2 * v->bp + v->a3 * delta;
    v->bp = 2.0f * band - v->bp;
    v->lp = 2.0f * low - v->lp;

    target = v->gate ? v->velocity * (0.16f + 0.84f * v->envelope) : 0.0f;
    t = (v->shape == 11 || v->shape == 17) ? 70.0f :
        (v->shape == 10 || v->shape == 16) ? 190.0f : 830.0f;
    v->level += (target - v->level) * (v->gate ? t : 180.0f) * v->dt;
    if (v->gate) --v->gate;
    v->envelope *= 1.0f - 0.48f * v->decay_rate;
    v->pluck *= 1.0f - v->decay_rate;
    return 0.68f * v->level * flux_sat(v->gain * low);
}
