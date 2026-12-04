// NEON CLASH - procedural audio: every sound effect is synthesised at start-up,
// and the music is a live synthwave sequencer running in the audio callback.

#define SR 44100

enum { SFX_SHOOT, SFX_SHOOT2, SFX_SPREAD, SFX_RAPID, SFX_RAIL, SFX_MISSILE, SFX_HIT, SFX_BOUNCE,
       SFX_EXPLODE, SFX_BIGBOOM, SFX_DASH, SFX_POWERUP, SFX_BEEP, SFX_GO, SFX_MOVE, SFX_SELECT,
       SFX_BACK, SFX_SPAWN, SFX_SHIELD, SFX_WAVE, SFX_ENEMYSHOT, SFX_LIFE, SFX_NOVA, SFX_STORM,
       SFX_PUCK, SFX_GOAL, SFX_BRICK, SFX_PADDLE, SFX_HEAL, SFX_REVIVE, SFX_RUMBLE, SFX_ZAP, SFX_FANFARE, SFX_LOSE, SFX_LASER, SFX_STEEL, SFX_DOWN, SFX_COUNT };

#define SFX_VOICES 6
static Sound sfx[SFX_COUNT][SFX_VOICES];
static int sfxNext[SFX_COUNT];
static bool audioOk = false;
static bool recAudio = false;
static float *sfxRaw[SFX_COUNT]; static int sfxLen[SFX_COUNT];
typedef struct { int frame; int id; float vol, pitch; } SfxEvent;
static SfxEvent *recEv; static int recEvN, recEvCap;
static float *recIntensity; static int recFrame; static int *recTrack;

static unsigned int nseed = 22222;
static inline float Noise(void) { nseed = nseed * 1664525u + 1013904223u; return ((nseed >> 9) / 4194304.0f) - 1.0f; }
static inline float Sq(float ph) { return fmodf(ph, 1.0f) < 0.5f ? 1.0f : -1.0f; }
static inline float Saw(float ph) { return 2.0f * fmodf(ph, 1.0f) - 1.0f; }
static inline float Tri(float ph) { float f = fmodf(ph, 1.0f); return f < 0.5f ? 4 * f - 1 : 3 - 4 * f; }
static inline float LpA(float fc) { return 1.0f - expf(-2.0f * PI * fc / SR); }
static inline float MidiHz(float n) { return 440.0f * powf(2.0f, (n - 69.0f) / 12.0f); }

static Sound WaveToSound(float *buf, int n) {
    short *pcm = (short *)MemAlloc(n * sizeof(short));
    float peak = 0.0001f;
    for (int i = 0; i < n; i++) if (fabsf(buf[i]) > peak) peak = fabsf(buf[i]);
    float g = peak > 1.0f ? 1.0f / peak : 1.0f;
    for (int i = 0; i < n; i++) {
        float fade = (i > n - 200) ? (n - i) / 200.0f : 1.0f;
        pcm[i] = (short)(Clamp(buf[i] * g * fade, -1, 1) * 32000);
    }
    Wave w = { .frameCount = (unsigned)n, .sampleRate = SR, .sampleSize = 16, .channels = 1, .data = pcm };
    Sound s = LoadSoundFromWave(w);
    MemFree(pcm);
    return s;
}

static void GenSfx(int id) {
    float dur = 0.2f;
    switch (id) {
        case SFX_SHOOT: case SFX_SHOOT2: dur = 0.12f; break;
        case SFX_SPREAD: dur = 0.18f; break;  case SFX_RAPID: dur = 0.07f; break;
        case SFX_RAIL: dur = 0.6f; break;     case SFX_MISSILE: dur = 0.3f; break;
        case SFX_HIT: dur = 0.2f; break;      case SFX_BOUNCE: dur = 0.05f; break;
        case SFX_EXPLODE: dur = 0.8f; break;  case SFX_BIGBOOM: dur = 2.2f; break;
        case SFX_DASH: dur = 0.24f; break;    case SFX_POWERUP: dur = 0.5f; break;
        case SFX_BEEP: dur = 0.2f; break;     case SFX_GO: dur = 0.8f; break;
        case SFX_MOVE: dur = 0.045f; break;   case SFX_SELECT: dur = 0.22f; break;
        case SFX_BACK: dur = 0.16f; break;    case SFX_SPAWN: dur = 0.35f; break;
        case SFX_SHIELD: dur = 0.6f; break;   case SFX_WAVE: dur = 1.3f; break;
        case SFX_ENEMYSHOT: dur = 0.16f; break; case SFX_LIFE: dur = 0.9f; break;
        case SFX_NOVA: dur = 2.6f; break;     case SFX_STORM: dur = 1.2f; break;
        case SFX_PUCK: dur = 0.12f; break;    case SFX_GOAL: dur = 1.6f; break;
        case SFX_BRICK: dur = 0.14f; break;   case SFX_PADDLE: dur = 0.12f; break;
        case SFX_HEAL: dur = 0.5f; break;     case SFX_REVIVE: dur = 1.0f; break;
        case SFX_RUMBLE: dur = 1.0f; break;   case SFX_ZAP: dur = 0.09f; break;
        case SFX_FANFARE: dur = 2.4f; break;  case SFX_LOSE: dur = 2.0f; break;
        case SFX_LASER: dur = 0.12f; break;   case SFX_STEEL: dur = 0.12f; break;
        case SFX_DOWN: dur = 1.2f; break;
    }
    int n = (int)(dur * SR);
    float *b = (float *)MemAlloc(n * sizeof(float));
    float ph = 0, ph2 = 0, lp = 0, lp2 = 0, hp = 0;
    for (int i = 0; i < n; i++) {
        float t = (float)i / SR, x = 0, f;
        switch (id) {
            case SFX_SHOOT:
                f = 1500 * expf(-t * 28) + 240; ph += f / SR;
                x = (Sq(ph) * 0.5f + sinf(ph * 2 * PI) * 0.5f) * expf(-t * 28) * 0.5f; break;
            case SFX_SHOOT2:
                f = 1100 * expf(-t * 24) + 200; ph += f / SR;
                x = (Saw(ph) * 0.6f + Sq(ph * 0.5f) * 0.3f) * expf(-t * 26) * 0.5f; break;
            case SFX_SPREAD:
                f = 700 * expf(-t * 18) + 120; ph += f / SR; lp += LpA(3200) * (Noise() - lp);
                x = (lp * 1.2f + Sq(ph) * 0.4f) * expf(-t * 20) * 0.6f; break;
            case SFX_RAPID:
                f = 2000 * expf(-t * 40) + 500; ph += f / SR;
                x = Sq(ph) * expf(-t * 55) * 0.35f; break;
            case SFX_RAIL:
                f = 3200 * expf(-t * 9) + 50; ph += f / SR; ph2 += (f * 1.01f) / SR;
                x = tanhf((Saw(ph) + Saw(ph2) + Noise() * expf(-t * 14) * 1.5f) * 1.6f) * expf(-t * 5) * 0.55f; break;
            case SFX_MISSILE:
                lp += LpA(500 + 4000 * t / dur) * (Noise() - lp);
                x = lp * 2.2f * (t < 0.02f ? t / 0.02f : expf(-(t - 0.02f) * 9)) * 0.6f; break;
            case SFX_HIT:
                f = 200 * expf(-t * 14) + 55; ph += f / SR;
                x = sinf(ph * 2 * PI) * expf(-t * 16) * 0.9f + Noise() * expf(-t * 45) * 0.6f; break;
            case SFX_BOUNCE:
                ph += 1200.0f / SR; x = sinf(ph * 2 * PI) * expf(-t * 80) * 0.3f; break;
            case SFX_EXPLODE:
                lp += LpA(2600 * expf(-t * 4) + 150) * (Noise() - lp);
                f = 95 * expf(-t * 5) + 32; ph += f / SR;
                x = tanhf((lp * 2.5f + sinf(ph * 2 * PI) * 0.9f) * 1.5f) * expf(-t * 5.5f); break;
            case SFX_BIGBOOM:
                lp += LpA(3000 * expf(-t * 2.5f) + 90) * (Noise() - lp);
                lp2 += LpA(400) * (lp - lp2);
                f = 70 * expf(-t * 2.5f) + 24; ph += f / SR;
                x = tanhf((lp * 2.0f + lp2 * 3.0f + sinf(ph * 2 * PI) * 1.1f) * 1.4f) * expf(-t * 2.2f); break;
            case SFX_DASH:
                lp += LpA(300 + 6000 * t / dur) * (Noise() - lp);
                hp = lp - lp2; lp2 += LpA(200) * (lp - lp2);
                x = hp * 2.5f * sinf(PI * t / dur) * 0.6f; break;
            case SFX_POWERUP: {
                int k = (int)(t / 0.075f); if (k > 4) k = 4;
                float notes[5] = { 72, 76, 79, 84, 88 };
                ph += MidiHz(notes[k]) / SR; float tt = t - k * 0.075f;
                x = (Sq(ph) * 0.4f + Tri(ph) * 0.5f) * expf(-tt * 10) * 0.45f; } break;
            case SFX_BEEP:
                ph += 660.0f / SR; x = (sinf(ph * 2 * PI) * 0.7f + Sq(ph) * 0.15f) * expf(-t * 12) * 0.6f; break;
            case SFX_GO:
                ph += 880.0f / SR; ph2 += 1320.0f / SR;
                x = (Sq(ph) * 0.3f + Sq(ph2) * 0.25f + sinf(ph * PI) * 0.3f) * expf(-t * 3.5f) * 0.6f; break;
            case SFX_MOVE:
                ph += 1700.0f / SR; x = sinf(ph * 2 * PI) * expf(-t * 90) * 0.35f; break;
            case SFX_SELECT:
                ph += (t < 0.07f ? 880.0f : 1320.0f) / SR;
                x = (Sq(ph) * 0.3f + sinf(ph * 2 * PI) * 0.4f) * expf(-fmodf(t, 0.07f) * 14) * 0.5f; break;
            case SFX_BACK:
                ph += (t < 0.07f ? 660.0f : 440.0f) / SR;
                x = Tri(ph) * expf(-fmodf(t, 0.07f) * 14) * 0.5f; break;
            case SFX_SPAWN:
                f = 200 + 900 * (t / dur); ph += f / SR;
                x = sinf(ph * 2 * PI) * sinf(PI * t / dur) * 0.3f; break;
            case SFX_SHIELD:
                hp = Noise() - lp; lp += LpA(3000) * (Noise() - lp);
                ph += 2400.0f / SR; ph2 += 3700.0f / SR;
                x = (hp * 0.5f * expf(-t * 20) + (sinf(ph * 2 * PI) + sinf(ph2 * 2 * PI)) * 0.3f * expf(-t * 7)) * 0.6f; break;
            case SFX_WAVE: {
                float notes[4] = { 57, 60, 64, 69 };
                for (int k = 0; k < 4; k++) {
                    float st = k * 0.09f; if (t < st) continue;
                    float pp = (t - st) * MidiHz(notes[k] + 12);
                    x += (Saw(pp) * 0.25f + Sq(pp * 0.5f) * 0.12f) * expf(-(t - st) * 2.5f);
                }
                lp += LpA(2500) * (x - lp); x = lp * 0.8f; } break;
            case SFX_ENEMYSHOT:
                f = 520 * expf(-t * 8) + 200; ph += f / SR;
                x = Sq(ph) * expf(-t * 18) * 0.3f; break;
            case SFX_LIFE: {
                float notes[8] = { 72, 76, 79, 84, 76, 79, 84, 91 };
                int k = (int)(t / 0.08f); if (k > 7) k = 7;
                ph += MidiHz(notes[k]) / SR;
                x = (Sq(ph) * 0.3f + Tri(ph) * 0.4f) * expf(-(t - k * 0.08f) * 8) * 0.5f; } break;
            case SFX_NOVA:
                if (t < 0.5f) { lp += LpA(200 + 8000 * t * 2) * (Noise() - lp); x = lp * (t / 0.5f) * 1.2f; }
                else {
                    float tt = t - 0.5f;
                    lp += LpA(3000 * expf(-tt * 2) + 80) * (Noise() - lp);
                    f = 60 * expf(-tt * 2) + 22; ph += f / SR;
                    x = tanhf((lp * 2.5f + sinf(ph * 2 * PI) * 1.2f) * 1.5f) * expf(-tt * 1.8f);
                } break;
            case SFX_PUCK:  // hard plastic thock
                f = 900 * expf(-t * 40) + 320; ph += f / SR;
                x = (sinf(ph * 2 * PI) * 0.8f + Noise() * expf(-t * 120) * 0.6f) * expf(-t * 35); break;
            case SFX_GOAL: { // horn chord + crowd-ish noise swell
                float env = (t < 0.05f ? t / 0.05f : 1) * expf(-t * 1.6f);
                ph += 220.0f / SR; ph2 += 277.2f / SR;
                lp += LpA(1500) * (Noise() - lp);
                x = tanhf((Saw(ph) + Saw(ph2) + Saw(ph * 1.4983f)) * 0.9f) * env * 0.6f + lp * env * 0.5f; } break;
            case SFX_BRICK:
                f = 1400 * expf(-t * 18) + 500; ph += f / SR;
                x = (Sq(ph) * 0.35f + Tri(ph * 2) * 0.4f + Noise() * expf(-t * 60) * 0.3f) * expf(-t * 26); break;
            case SFX_PADDLE:
                ph += 420.0f / SR; ph2 += 840.0f / SR;
                x = (sinf(ph * 2 * PI) * 0.7f + Tri(ph2) * 0.3f) * expf(-t * 30); break;
            case SFX_HEAL: {
                float notes[3] = { 76, 81, 88 };
                int k = (int)(t / 0.1f); if (k > 2) k = 2;
                ph += MidiHz(notes[k]) / SR;
                x = (sinf(ph * 2 * PI) * 0.6f + Tri(ph * 2) * 0.2f) * expf(-(t - k * 0.1f) * 9) * 0.5f; } break;
            case SFX_REVIVE: {
                float notes[6] = { 69, 72, 76, 81, 84, 88 };
                int k = (int)(t / 0.07f); if (k > 5) k = 5;
                ph += MidiHz(notes[k]) / SR;
                x = (Sq(ph) * 0.25f + sinf(ph * 2 * PI) * 0.4f) * expf(-(t - k * 0.07f) * 5) * 0.5f; } break;
            case SFX_RUMBLE:
                lp += LpA(160) * (Noise() - lp);
                ph += (40 + 20 * t) / SR;
                x = (lp * 4 + sinf(ph * 2 * PI) * 0.5f) * sinf(PI * t / dur) * 0.7f; break;
            case SFX_ZAP:
                f = 2500 + 1500 * sinf(t * 400); ph += f / SR;
                x = (Sq(ph) * 0.3f + Noise() * 0.3f) * expf(-t * 40); break;
            case SFX_FANFARE: {
                float notes[7] = { 60, 64, 67, 72, 67, 72, 76 };
                float times[7] = { 0, 0.12f, 0.24f, 0.36f, 0.6f, 0.72f, 0.9f };
                for (int k = 0; k < 7; k++) {
                    if (t < times[k]) continue;
                    float tt = t - times[k];
                    float pp = tt * MidiHz(notes[k]);
                    float len = k == 6 ? 1.2f : 0.2f;
                    x += (Saw(pp) * 0.25f + Sq(pp) * 0.15f) * expf(-tt * (k == 6 ? 2.5f : 12)) * (tt < len ? 1 : 0.3f);
                }
                lp += LpA(3500) * (x - lp); x = lp * 0.9f; } break;
            case SFX_LOSE: {
                float notes[4] = { 67, 63, 60, 55 };
                int k = (int)(t / 0.35f); if (k > 3) k = 3;
                ph += MidiHz(notes[k]) * (1 - 0.02f * t) / SR;
                x = (Saw(ph) * 0.3f + Sq(ph * 0.5f) * 0.2f) * expf(-(t - k * 0.35f) * (k == 3 ? 1.5f : 4)) * 0.5f;
                lp += LpA(1800) * (x - lp); x = lp; } break;
            case SFX_LASER:
                f = 2600 * expf(-t * 22) + 400; ph += f / SR;
                x = Sq(ph) * expf(-t * 30) * 0.35f; break;
            case SFX_STEEL:
                ph += 1800.0f / SR; ph2 += 2730.0f / SR;
                x = (sinf(ph * 2 * PI) + sinf(ph2 * 2 * PI) * 0.7f) * expf(-t * 35) * 0.3f; break;
            case SFX_DOWN:
                f = 600 * expf(-t * 2) + 60; ph += f / SR;
                x = (Saw(ph) * 0.4f + Sq(ph * 0.5f) * 0.2f) * expf(-t * 2.5f) * 0.5f; break;
            case SFX_STORM:
                f = 110 + 40 * sinf(t * 30); ph += f / SR; ph2 += (f * 1.5f) / SR;
                x = tanhf((Saw(ph) + Saw(ph2)) * 1.5f) * sinf(PI * t / dur) * 0.5f; break;
        }
        b[i] = x;
    }
    if (recAudio) { sfxRaw[id] = b; sfxLen[id] = n; return; }
    Sound s = WaveToSound(b, n);
    MemFree(b);
    sfx[id][0] = s;
    for (int v = 1; v < SFX_VOICES; v++) sfx[id][v] = LoadSoundAlias(s);
}

static void PlaySfx(int id, float vol, float pitch) {
    if (recAudio) {
        if (recEvN >= recEvCap) { recEvCap = recEvCap ? recEvCap * 2 : 4096; recEv = (SfxEvent *)realloc(recEv, recEvCap * sizeof(SfxEvent)); }
        recEv[recEvN++] = (SfxEvent){ recFrame, id, vol * (S.sfxVol / 10.0f), pitch };
        return;
    }
    if (!audioOk || id < 0 || id >= SFX_COUNT) return;
    int v = sfxNext[id]; sfxNext[id] = (v + 1) % SFX_VOICES;
    Sound s = sfx[id][v];
    SetSoundVolume(s, vol * (S.sfxVol / 10.0f));
    SetSoundPitch(s, pitch);
    PlaySound(s);
}

//------------------------------------------------------------------ music sequencer
// Each track is a small song definition played by the same live synth: tempo, chords, bass and
// arp patterns and drum masks. Intensity (0 menu, 1 play, 2 intense) brings layers in and out.
enum { LEAD_SAWSQ, LEAD_PULSE, LEAD_BELL, LEAD_SUPERSAW, LEAD_FLUTE, LEAD_PLUCK };
#define H 98      // hold the previous note
#define R 99      // rest
typedef struct {
    const char *name;
    float bpm;
    int chords[4][3];
    int roots[4];
    unsigned short kick, snare, hat, ohat;     // 16-step masks, bit n = step n
    signed char bass[16];                       // semitones above the bar root, -1 rest
    signed char arp[16];                        // chord tone 0..2, 3 = root up an octave, -1 rest
    float arpPw, arpLevel, padLevel, bassLevel, leadLevel, cutoff;
    bool drumsAlways;                           // kick/hats play even at menu intensity
    int tonic;                                  // midi note the melody is written against
    int leadType; float leadFrom, glide, vib;   // lead instrument, intensity it comes in at
    signed char mel[4][16];                     // the tune: semitones from tonic, H hold, R rest
} Song;

#define NUM_TRACKS 8
static const Song SONGS[NUM_TRACKS] = {
    { "NEON DRIVE", 122, { { 57, 60, 64 }, { 53, 57, 60 }, { 55, 60, 64 }, { 55, 59, 62 } }, { 45, 41, 48, 43 },
      0x1111, 0x1010, 0x4444, 0xAAAA,
      { 0, -1, 0, -1, 0, -1, 12, -1, 0, -1, 0, -1, 0, -1, 12, -1 },
      { 0, 1, 2, 3, 2, 1, 0, 1, 2, 3, 2, 1, 0, 2, 1, 3 }, 0.30f, 0.8f, 1.0f, 1.0f, 1.0f, 1.0f, false,
      69, LEAD_SAWSQ, 0.8f, 1, 0.006f,
      { { 0, H, H, 3, H, H, 7, H, 12, H, H, 10, H, 7, H, H },
        { 8, H, H, 7, H, H, 5, H, 3, H, H, H, R, R, 0, 3 },
        { 7, H, H, 3, H, H, 7, H, 10, H, 12, H, 10, H, 7, H },
        { 10, H, H, 7, H, H, 5, H, 2, H, H, H, R, R, R, R } } },
    { "MIDNIGHT GRID", 92, { { 57, 62, 65 }, { 58, 62, 65 }, { 57, 60, 65 }, { 55, 60, 64 } }, { 38, 46, 41, 48 },
      0x0401, 0x0100, 0x5555, 0x0000,
      { 0, -1, -1, -1, -1, -1, -1, -1, 0, -1, -1, -1, 7, -1, -1, -1 },
      { 0, -1, 1, -1, 2, -1, 3, -1, 2, -1, 1, -1, 0, -1, 2, -1 }, 0.50f, 0.6f, 1.6f, 0.8f, 0.9f, 0.7f, true,
      74, LEAD_FLUTE, 0.0f, 1, 0.012f,
      { { 7, H, H, H, H, H, 5, H, 3, H, H, H, H, H, R, R },
        { 3, H, H, H, 2, H, 0, H, -2, H, H, H, H, H, R, R },
        { 0, H, H, H, H, H, 3, H, 7, H, H, H, H, H, 5, H },
        { 2, H, H, H, H, H, -2, H, 0, H, H, H, H, H, H, H } } },
    { "OVERCLOCK", 140, { { 55, 59, 64 }, { 55, 60, 64 }, { 55, 59, 62 }, { 54, 57, 62 } }, { 40, 36, 43, 38 },
      0x1111, 0x1010, 0xFFFF, 0x4444,
      { 0, 0, 12, 0, 0, 0, 12, 0, 0, 0, 12, 0, 0, 12, 0, 12 },
      { 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3, 3, 2, 1, 0 }, 0.25f, 0.5f, 0.8f, 1.1f, 0.9f, 1.2f, false,
      64, LEAD_PULSE, 0.8f, 0, 0.0f,
      { { 0, R, 7, R, 12, R, 7, R, 0, R, 7, R, 15, R, 14, 12 },
        { 8, R, 12, R, 15, R, 12, R, 8, R, 12, R, 17, R, 15, 12 },
        { 3, R, 10, R, 15, R, 10, R, 3, R, 10, R, 19, R, 17, 15 },
        { 10, R, 14, R, 17, R, 14, R, 10, H, H, H, 12, R, 14, R } } },
    { "SINGULARITY", 108, { { 55, 60, 63 }, { 56, 60, 63 }, { 56, 60, 65 }, { 55, 59, 62 } }, { 36, 44, 41, 43 },
      0x0909, 0x1010, 0xC444, 0x2222,
      { 0, -1, -1, 0, -1, -1, 0, -1, 0, -1, -1, 0, -1, -1, 7, -1 },
      { 0, -1, 2, -1, 1, -1, 3, -1, 0, -1, 2, -1, 1, -1, 3, 2 }, 0.15f, 0.7f, 1.3f, 1.2f, 1.1f, 0.8f, false,
      72, LEAD_BELL, 0.8f, 0, 0.004f,
      { { 0, H, H, H, H, H, -1, H, 0, H, H, H, R, R, R, R },
        { -4, H, H, H, H, H, -5, H, -9, H, H, H, R, R, R, R },
        { -7, H, H, H, -4, H, H, H, 0, H, H, H, -1, H, -4, H },
        { -5, H, H, H, H, H, H, H, -1, H, H, H, 2, H, H, H } } },
    { "BLACK ICE", 128, { { 54, 57, 61 }, { 54, 57, 62 }, { 57, 61, 64 }, { 56, 59, 64 } }, { 42, 38, 45, 40 },
      0x1111, 0x1010, 0x4444, 0xAAAA,
      { 0, -1, 0, 12, 0, -1, 0, 12, 0, -1, 0, 12, 0, -1, 7, 12 },
      { 0, 2, 1, 3, 0, 2, 1, 3, 0, 2, 1, 3, 2, 1, 0, 2 }, 0.35f, 0.7f, 1.0f, 1.0f, 0.9f, 1.0f, false,
      66, LEAD_SUPERSAW, 0.8f, 1, 0.008f,
      { { 0, H, H, R, 7, H, H, R, 5, H, H, R, 3, H, 0, H },
        { 8, H, H, R, 7, H, H, R, 5, H, 3, H, 5, H, H, H },
        { 3, H, H, R, 7, H, H, R, 10, H, H, R, 12, H, 10, H },
        { 10, H, H, R, 14, H, H, R, 12, H, 10, H, 7, H, H, H } } },
    { "PULSE RUNNER", 132, { { 55, 58, 62 }, { 55, 58, 63 }, { 53, 58, 62 }, { 53, 57, 60 } }, { 43, 39, 46, 41 },
      0x1111, 0x1010, 0x4444, 0xAAAA,
      { 0, -1, 12, -1, 0, -1, 12, -1, 0, -1, 12, -1, 0, -1, 12, 7 },
      { 0, 1, 2, 1, 0, 1, 2, 1, 3, 2, 1, 2, 3, 2, 1, 2 }, 0.30f, 0.6f, 0.9f, 1.0f, 1.0f, 1.1f, false,
      67, LEAD_PLUCK, 0.8f, 0, 0.0f,
      { { 0, R, 3, R, 7, R, 10, H, R, R, 7, R, 10, R, 12, R },
        { 8, R, 7, R, 3, R, 0, H, R, R, 3, R, 7, R, 8, R },
        { 3, R, 7, R, 10, R, 15, H, R, R, 14, R, 12, R, 10, R },
        { 14, R, 12, R, 10, R, 9, H, H, H, 5, R, 7, R, R, R } } },
    { "HYPERSWARM", 150, { { 57, 62, 65 }, { 58, 62, 65 }, { 55, 58, 62 }, { 57, 61, 64 } }, { 38, 46, 43, 45 },
      0x5151, 0x1010, 0xFFFF, 0x4444,
      { 0, 0, 0, 12, 0, 0, 0, 12, 0, 0, 0, 12, 0, 0, 7, 12 },
      { 0, 1, 2, 3, 2, 1, 0, 1, 2, 3, 2, 1, 3, 2, 3, 1 }, 0.20f, 0.6f, 0.8f, 1.2f, 1.1f, 1.3f, false,
      62, LEAD_SAWSQ, 0.8f, 0, 0.0f,
      { { 12, R, 12, 10, 12, R, 15, R, 12, R, 10, R, 8, R, 7, R },
        { 8, R, 8, 7, 8, R, 12, R, 8, R, 7, R, 5, R, 3, R },
        { 5, R, 5, 3, 5, R, 10, R, 8, R, 7, R, 5, R, 3, R },
        { 7, R, 11, R, 14, R, 13, R, 11, R, 7, R, 11, H, H, H } } },
    { "AFTERGLOW", 116, { { 58, 62, 65 }, { 55, 58, 62 }, { 55, 58, 63 }, { 57, 60, 65 } }, { 46, 43, 39, 41 },
      0x0481, 0x1010, 0x5555, 0x2020,
      { 0, -1, -1, 0, -1, -1, 12, -1, -1, 0, -1, -1, 7, -1, 12, -1 },
      { 0, 1, 2, 1, 3, 1, 2, 1, 0, 1, 2, 1, 3, 2, 1, 2 }, 0.40f, 0.6f, 1.2f, 1.0f, 1.0f, 0.9f, false,
      70, LEAD_FLUTE, 0.8f, 1, 0.010f,
      { { 0, H, 2, H, 4, H, 7, H, H, H, 4, H, 2, H, 0, H },
        { 9, H, H, H, 7, H, 4, H, 2, H, H, H, R, R, R, R },
        { 5, H, 7, H, 9, H, 12, H, H, H, 9, H, 7, H, 5, H },
        { 7, H, H, H, 11, H, H, H, 14, H, H, H, 12, H, 11, H } } },
};
#undef H
#undef R

static AudioStream musStream;
static volatile float musTarget = 0.0f;     // 0 menu, 1 play, 2 intense
static volatile float musVolume = 0.7f;
static volatile int musReq = 1;             // requested track (-1 = silence)
static volatile float musLevel[6];          // kick, snare, hat, bass, arp, lead envelopes for the jukebox visualiser

#define DELAY_MAX 26000
typedef struct {
    float intensity;
    int cur; float fade;
    int step; double stepPos; int bar;
    float bFreq, bPh, bEnv, bLp1, bLp2, bFenv;
    float aFreq, aPh, aEnv;
    float lFreq, lTarget, lPh, lPh2, lPh3, lEnv, lVib, lMod, lLp, lNoteT; bool lGate;
    float pPh[6], pFreq[6], pLpL, pLpR, pLp2L, pLp2R;
    float kPh, kEnv, kT, sEnv, hEnv, hLp, hVol;
    float dl[DELAY_MAX], dr[DELAY_MAX]; int dLen, dPos;
} Synth;
static Synth syn;


static void SynthLoadSong(int idx) {
    if (idx < 0 || idx >= NUM_TRACKS) idx = 0;
    syn.cur = idx;
    const Song *s = &SONGS[idx];
    syn.step = 0; syn.stepPos = 0; syn.bar = 0;
    syn.dLen = (int)(SR * 60.0 / s->bpm / 4.0 * 3); if (syn.dLen > DELAY_MAX) syn.dLen = DELAY_MAX;
    memset(syn.dl, 0, sizeof(syn.dl)); memset(syn.dr, 0, sizeof(syn.dr)); syn.dPos = 0;
    for (int v = 0; v < 6; v++) syn.pFreq[v] = MidiHz((float)s->chords[0][v / 2]) * ((v & 1) ? 1.003f : 0.997f);
    syn.bEnv = syn.aEnv = syn.lEnv = syn.kEnv = syn.sEnv = syn.hEnv = 0; syn.lGate = false;
}

static void SynthStep(void) {
    const Song *s = &SONGS[syn.cur];
    int st = syn.step, ch = syn.bar & 3;
    float I = syn.intensity;
    bool drums = I > 0.5f || s->drumsAlways;
    if (s->bass[st] >= 0) { syn.bFreq = MidiHz((float)(s->roots[ch] + s->bass[st])); syn.bEnv = 1.0f; syn.bFenv = 1.0f; }
    if (s->arp[st] >= 0) {
        int k = s->arp[st];
        int n = (k == 3 ? s->chords[ch][0] + 12 : s->chords[ch][k]) + 12;
        syn.aFreq = MidiHz((float)n); syn.aEnv = 1.0f;
    }
    // the tune: each track has its own 4-bar melody and lead instrument
    if (I >= s->leadFrom - 0.05f) {
        int v = s->mel[ch][st];
        if (v == 99) syn.lGate = false;
        else if (v != 98) {
            syn.lTarget = MidiHz((float)(s->tonic + v));
            if (s->glide < 0.5f || syn.lEnv < 0.05f) syn.lFreq = syn.lTarget;
            syn.lGate = true; syn.lNoteT = 0; syn.lMod = 1;
            if (s->leadType == LEAD_PLUCK || s->leadType == LEAD_BELL || s->leadType == LEAD_PULSE) syn.lEnv = 1;
        }
    } else syn.lGate = false;
    if (drums && (s->kick >> st & 1)) { syn.kEnv = s->drumsAlways && I < 0.5f ? 0.6f : 1.0f; syn.kT = 0; }
    if ((I > 1.4f || (s->drumsAlways && I > 0.5f)) && (s->snare >> st & 1)) syn.sEnv = 1.0f;
    if (drums && (s->hat >> st & 1)) { syn.hEnv = 1.0f; syn.hVol = s->drumsAlways && I < 0.5f ? 0.25f : 0.45f; }
    else if (I > 1.4f && (s->ohat >> st & 1)) { syn.hEnv = 1.0f; syn.hVol = 0.22f; }
    if (st == 0) {
        for (int v = 0; v < 3; v++) {
            float f = MidiHz((float)s->chords[ch][v]);
            syn.pFreq[v * 2] = f * 0.997f; syn.pFreq[v * 2 + 1] = f * 1.003f;
        }
    }
}

static void MusicCallback(void *buffer, unsigned int frames) {
    short *out = (short *)buffer;
    const Song *s = &SONGS[syn.cur];
    double spStep = SR * 60.0 / s->bpm / 4.0;
    float vol = musVolume;
    int req = musReq;
    for (unsigned int i = 0; i < frames; i++) {
        // crossfade: dip out, swap song, come back in
        if (req != syn.cur || req < 0) {
            syn.fade -= 1.0f / (SR * 0.7f);
            if (syn.fade <= 0) {
                syn.fade = 0;
                if (req >= 0 && req != syn.cur) { SynthLoadSong(req); s = &SONGS[syn.cur]; spStep = SR * 60.0 / s->bpm / 4.0; }
            }
        } else if (syn.fade < 1) { syn.fade += 1.0f / (SR * 0.5f); if (syn.fade > 1) syn.fade = 1; }
        syn.intensity += (musTarget - syn.intensity) * 0.00002f;
        if (syn.stepPos <= 0) {
            SynthStep();
            syn.stepPos += spStep;
            syn.step = (syn.step + 1) & 15;
            if (syn.step == 0) syn.bar++;
        }
        syn.stepPos -= 1.0;
        float I = syn.intensity;

        float kick = 0;
        if (syn.kEnv > 0.0005f) {
            float kf = 45 + 110 * expf(-syn.kT * 30); syn.kPh += kf / SR; syn.kT += 1.0f / SR;
            kick = sinf(syn.kPh * 2 * PI) * syn.kEnv; syn.kEnv *= 0.99975f;
        }
        float duck = 1.0f - 0.55f * syn.kEnv * (I > 0.5f ? 1 : 0.3f);
        float snare = 0;
        if (syn.sEnv > 0.0005f) { snare = (Noise() * 0.7f + sinf(syn.kPh * 4.2f) * 0.2f) * syn.sEnv; syn.sEnv *= 0.99955f; }
        float hat = 0;
        if (syn.hEnv > 0.0005f) { float nz = Noise(); syn.hLp += 0.5f * (nz - syn.hLp); hat = (nz - syn.hLp) * syn.hEnv * syn.hVol; syn.hEnv *= 0.9985f; }
        syn.bPh += syn.bFreq / SR;
        float bx = Saw(syn.bPh) * 0.7f + Sq(syn.bPh * 0.5f) * 0.3f;
        float cut = (180 + (400 + 900 * Clamp(I, 0, 2) * 0.5f) * syn.bFenv) * s->cutoff;
        float a = LpA(cut); syn.bLp1 += a * (bx - syn.bLp1); syn.bLp2 += a * (syn.bLp1 - syn.bLp2);
        float bass = syn.bLp2 * syn.bEnv * 0.55f * s->bassLevel;
        syn.bEnv *= 0.99988f; syn.bFenv *= 0.9994f;
        syn.aPh += syn.aFreq / SR;
        float arp = (fmodf(syn.aPh, 1.0f) < s->arpPw ? 1.0f : -1.0f) * syn.aEnv * (0.10f + 0.05f * Clamp(I, 0, 1)) * s->arpLevel;
        syn.aEnv *= 0.99965f;
        float lead = 0;
        {
            int lt = s->leadType;
            bool decays = lt == LEAD_PLUCK || lt == LEAD_BELL || lt == LEAD_PULSE;
            if (syn.lGate && !decays) syn.lEnv += (1 - syn.lEnv) * (lt == LEAD_FLUTE ? 0.0009f : 0.004f);
            else if (syn.lGate && decays) syn.lEnv *= (lt == LEAD_PULSE ? 0.99993f : 0.99982f);
            else syn.lEnv *= (lt == LEAD_FLUTE ? 0.9994f : 0.9990f);
        }
        if (syn.lEnv > 0.001f) {
            const float sr = (float)SR;
            syn.lFreq += (syn.lTarget - syn.lFreq) * (s->glide > 0.5f ? 0.0025f : 1.0f);
            syn.lNoteT += 1.0f / sr; syn.lVib += 5.2f / sr;
            float vib = s->vib * Clamp((syn.lNoteT - 0.15f) * 4, 0, 1);
            float f = syn.lFreq * (1.0f + vib * sinf(syn.lVib * 2 * PI));
            syn.lPh += f / sr; syn.lPh2 += f * 1.0075f / sr; syn.lPh3 += f * 0.9925f / sr;
            if (syn.lPh > 1000) syn.lPh -= 1000; if (syn.lPh2 > 1000) syn.lPh2 -= 1000; if (syn.lPh3 > 1000) syn.lPh3 -= 1000;
            float x = 0;
            switch (s->leadType) {
                case LEAD_SAWSQ: x = Saw(syn.lPh) * 0.5f + Sq(syn.lPh) * 0.3f; break;
                case LEAD_PULSE: x = (fmodf(syn.lPh, 1.0f) < 0.125f ? 1.0f : -0.3f) * 0.7f; break;
                case LEAD_BELL: syn.lMod *= 0.99985f; x = sinf(2 * PI * syn.lPh + 2.6f * syn.lMod * sinf(2 * PI * syn.lPh2 * 3.5f)) * 0.9f; break;
                case LEAD_SUPERSAW: x = (Saw(syn.lPh) + Saw(syn.lPh2) + Saw(syn.lPh3)) * 0.3f; break;
                case LEAD_FLUTE: x = Tri(syn.lPh) * 0.85f + Noise() * 0.06f; break;
                case LEAD_PLUCK: { float sw = Saw(syn.lPh); syn.lLp += LpA(500 + 6000 * syn.lEnv) * (sw - syn.lLp); x = syn.lLp * 1.2f; } break;
            }
            // at high intensity the tune gets an octave double on top
            if (I > 1.4f) x += Saw(syn.lPh * 2) * 0.18f * Clamp((I - 1.4f) / 0.6f, 0, 1);
            float gain = Clamp((I - s->leadFrom + 0.6f) / 0.6f, 0, 1);
            lead = x * syn.lEnv * 0.13f * s->leadLevel * gain;
        }
        float pl = 0, pr = 0;
        for (int v = 0; v < 6; v++) { syn.pPh[v] += syn.pFreq[v] / SR; if (syn.pPh[v] > 1000) syn.pPh[v] -= 1000; float sw = Saw(syn.pPh[v]); if (v & 1) pr += sw; else pl += sw; }
        float pa = LpA((700 + 700 * Clamp(I, 0, 2)) * s->cutoff);
        syn.pLpL += pa * (pl - syn.pLpL); syn.pLpR += pa * (pr - syn.pLpR);
        syn.pLp2L += pa * (syn.pLpL - syn.pLp2L); syn.pLp2R += pa * (syn.pLpR - syn.pLp2R);
        float padL = syn.pLp2L * 0.06f * s->padLevel, padR = syn.pLp2R * 0.06f * s->padLevel;
        if (syn.bPh > 1000) syn.bPh -= 1000; if (syn.aPh > 1000) syn.aPh -= 1000; if (syn.lPh > 1000) syn.lPh -= 1000; if (syn.kPh > 1000) syn.kPh -= 1000;

        float send = arp + lead;
        float dL = syn.dl[syn.dPos], dR = syn.dr[syn.dPos];
        syn.dl[syn.dPos] = send + dR * 0.42f;
        syn.dr[syn.dPos] = dL * 0.42f;
        syn.dPos = (syn.dPos + 1) % syn.dLen;

        float L = kick * 0.75f + snare * 0.32f + hat * 0.35f + (bass + padL) * duck + arp * 0.8f + lead + dL * 0.45f;
        float R = kick * 0.75f + snare * 0.32f + hat * 0.35f + (bass + padR) * duck + arp * 0.6f + lead + dR * 0.45f;
        float g = vol * syn.fade;
        L = tanhf(L * 0.9f) * g; R = tanhf(R * 0.9f) * g;
        out[i * 2] = (short)(L * 30000); out[i * 2 + 1] = (short)(R * 30000);
    }
    musLevel[0] = syn.kEnv; musLevel[1] = syn.sEnv; musLevel[2] = syn.hEnv * syn.hVol * 2;
    musLevel[3] = syn.bEnv; musLevel[4] = syn.aEnv; musLevel[5] = syn.lEnv * Clamp((syn.intensity - SONGS[syn.cur].leadFrom + 0.6f) / 0.6f, 0, 1);
}

static void SynthInit(void) {
    memset(&syn, 0, sizeof(syn));
    SynthLoadSong(1);
    syn.fade = 0;
}

// Recording mode: no audio device, everything is mixed offline into a WAV at the end
static void AudioInitRecord(int maxFrames) {
    recAudio = true;
    for (int i = 0; i < SFX_COUNT; i++) GenSfx(i);
    SynthInit();
    recIntensity = (float *)calloc(maxFrames + 1, sizeof(float));
    recTrack = (int *)calloc(maxFrames + 1, sizeof(int));
}

static void AudioRecordFrame(int frame, float intensity, int track) { recFrame = frame; recIntensity[frame] = intensity; if (recTrack) recTrack[frame] = track; }

static void AudioWriteWav(const char *path, int frames) {
    int spf = SR / 60, total = frames * spf;
    float *L = (float *)calloc(total, sizeof(float)), *R = (float *)calloc(total, sizeof(float));
    short tmp[2 * 735];
    musVolume = 0.55f * (S.musicVol / 10.0f);
    for (int f = 0; f < frames; f++) {
        musTarget = recIntensity[f]; musReq = recTrack[f];
        MusicCallback(tmp, spf);
        for (int i = 0; i < spf; i++) { L[f * spf + i] += tmp[i * 2] / 32768.0f; R[f * spf + i] += tmp[i * 2 + 1] / 32768.0f; }
    }
    for (int e = 0; e < recEvN; e++) {
        SfxEvent *ev = &recEv[e];
        float *b = sfxRaw[ev->id]; int n = sfxLen[ev->id];
        int start = ev->frame * spf;
        for (int i = 0; start + i < total; i++) {
            float src = i * ev->pitch; int k = (int)src;
            if (k + 1 >= n) break;
            float s = (b[k] + (b[k + 1] - b[k]) * (src - k)) * ev->vol * 0.8f;
            L[start + i] += s; R[start + i] += s;
        }
    }
    FILE *fp = fopen(path, "wb");
    if (!fp) return;
    int dataBytes = total * 4;
    unsigned char h[44] = { 'R','I','F','F' };
    #define W32(o, v) do { h[o] = (v) & 255; h[o+1] = ((v) >> 8) & 255; h[o+2] = ((v) >> 16) & 255; h[o+3] = ((v) >> 24) & 255; } while (0)
    W32(4, 36 + dataBytes); memcpy(h + 8, "WAVEfmt ", 8); W32(16, 16); h[20] = 1; h[22] = 2;
    W32(24, SR); W32(28, SR * 4); h[32] = 4; h[34] = 16; memcpy(h + 36, "data", 4); W32(40, dataBytes);
    fwrite(h, 1, 44, fp);
    for (int i = 0; i < total; i++) {
        short s[2] = { (short)(tanhf(L[i]) * 32000), (short)(tanhf(R[i]) * 32000) };
        fwrite(s, 2, 2, fp);
    }
    fclose(fp); free(L); free(R);
}

// Offline preview: every track for `secs` seconds each, intensity ramping play -> intense
static void RenderMusicPreview(const char *path, float secs) {
    SynthInit();
    int per = (int)(secs * SR), total = per * NUM_TRACKS;
    short *buf = (short *)malloc(sizeof(short) * 2 * total);
    musVolume = 0.6f;
    for (int t = 0; t < NUM_TRACKS; t++) {
        musReq = t;
        for (int i = 0; i < per; i += 1024) {
            int n = per - i < 1024 ? per - i : 1024;
            musTarget = i < per / 2 ? 1.0f : 2.0f;
            MusicCallback(buf + 2 * (t * per + i), n);
        }
    }
    FILE *fp = fopen(path, "wb");
    int dataBytes = total * 4;
    unsigned char h[44] = { 'R','I','F','F' };
    W32(4, 36 + dataBytes); memcpy(h + 8, "WAVEfmt ", 8); W32(16, 16); h[20] = 1; h[22] = 2;
    W32(24, SR); W32(28, SR * 4); h[32] = 4; h[34] = 16; memcpy(h + 36, "data", 4); W32(40, dataBytes);
    fwrite(h, 1, 44, fp); fwrite(buf, 4, total, fp); fclose(fp); free(buf);
}

static void AudioInit(void) {
    InitAudioDevice();
    if (!IsAudioDeviceReady()) { TraceLog(LOG_WARNING, "NEONCLASH: no audio device"); return; }
    audioOk = true;
    for (int i = 0; i < SFX_COUNT; i++) GenSfx(i);
    SynthInit();
    SetAudioStreamBufferSizeDefault(2048);
    musStream = LoadAudioStream(SR, 16, 2);
    SetAudioStreamCallback(musStream, MusicCallback);
    PlayAudioStream(musStream);
}

//------------------------------------------------------------------ "my music": OGG/MP3/WAV files in ./music
static FilePathList myFiles; static bool myScanned = false; static int myCount = 0;
static int myOrder[256]; static int myPos = -1;
static Music myMusic; static bool myPlaying = false;

static int MyMusicCount(void) {
    if (!myScanned) {
        myScanned = true;
        if (DirectoryExists("music")) {
            myFiles = LoadDirectoryFilesEx("music", ".ogg;.mp3;.wav", false);
            myCount = (int)myFiles.count; if (myCount > 256) myCount = 256;
            for (int i = 0; i < myCount; i++) myOrder[i] = i;
            for (int i = myCount - 1; i > 0; i--) { int j = rand() % (i + 1); int t = myOrder[i]; myOrder[i] = myOrder[j]; myOrder[j] = t; }
        }
        TraceLog(LOG_INFO, "NEONCLASH: %d file(s) in music folder", myCount);
    }
    return myCount;
}

static const char *myNowPlaying = "";
static void MyMusicNext(void) {
    if (myPlaying) { StopMusicStream(myMusic); UnloadMusicStream(myMusic); myPlaying = false; }
    for (int tries = 0; tries < myCount; tries++) {
        myPos = (myPos + 1) % myCount;
        const char *path = myFiles.paths[myOrder[myPos]];
        myMusic = LoadMusicStream(path);
        if (IsMusicValid(myMusic)) {
            myMusic.looping = false; PlayMusicStream(myMusic); myPlaying = true;
            myNowPlaying = GetFileNameWithoutExt(path);
            return;
        }
    }
}

static void AudioUpdate(int track, bool useMine) {
    if (!audioOk) return;
    float mv = 0.55f * (S.musicVol / 10.0f);
    if (useMine && MyMusicCount() > 0) {
        musReq = -1;                       // fade the synth out
        if (!myPlaying) MyMusicNext();
        if (myPlaying) {
            SetMusicVolume(myMusic, S.musicVol / 10.0f);
            UpdateMusicStream(myMusic);
            if (!IsMusicStreamPlaying(myMusic) || GetMusicTimePlayed(myMusic) >= GetMusicTimeLength(myMusic) - 0.05f) MyMusicNext();
        }
    } else {
        if (myPlaying) { StopMusicStream(myMusic); UnloadMusicStream(myMusic); myPlaying = false; }
        musReq = track;
    }
    musVolume = mv;
    musTarget = A.musicIntensity;
}
