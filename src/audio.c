// NEON CLASH - procedural audio: every sound effect is synthesised at start-up,
// and the music is a live synthwave sequencer running in the audio callback.

#define SR 44100

enum { SFX_SHOOT, SFX_SHOOT2, SFX_SPREAD, SFX_RAPID, SFX_RAIL, SFX_MISSILE, SFX_HIT, SFX_BOUNCE,
       SFX_EXPLODE, SFX_BIGBOOM, SFX_DASH, SFX_POWERUP, SFX_BEEP, SFX_GO, SFX_MOVE, SFX_SELECT,
       SFX_BACK, SFX_SPAWN, SFX_SHIELD, SFX_WAVE, SFX_ENEMYSHOT, SFX_LIFE, SFX_NOVA, SFX_STORM, SFX_COUNT };

#define SFX_VOICES 6
static Sound sfx[SFX_COUNT][SFX_VOICES];
static int sfxNext[SFX_COUNT];
static bool audioOk = false;
static bool recAudio = false;
static float *sfxRaw[SFX_COUNT]; static int sfxLen[SFX_COUNT];
typedef struct { int frame; int id; float vol, pitch; } SfxEvent;
static SfxEvent *recEv; static int recEvN, recEvCap;
static float *recIntensity; static int recFrame;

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
static AudioStream musStream;
static volatile float musTarget = 0.0f;     // 0 menu, 1 play, 2 intense
static volatile float musVolume = 0.7f;

typedef struct {
    float intensity;
    int step; double stepPos; int bar;
    // bass
    float bFreq, bPh, bEnv, bLp1, bLp2, bFenv;
    // arp
    float aFreq, aPh, aEnv;
    // lead
    float lFreq, lTarget, lPh, lEnv, lVib;
    // pad
    float pPh[6], pFreq[6], pLpL, pLpR, pLp2L, pLp2R;
    // drums
    float kPh, kEnv, kT, sEnv, hEnv, hLp, hVol;
    // delay
    float *dl, *dr; int dLen, dPos;
    // lead motif
    int motif[16];
} Synth;
static Synth syn;

static const int CHORDS[4][3] = { { 57, 60, 64 }, { 53, 57, 60 }, { 55, 60, 64 }, { 55, 59, 62 } }; // Am F C G
static const int ROOTS[4] = { 45, 41, 48, 43 };

static void MakeMotif(void) {
    for (int i = 0; i < 16; i++) syn.motif[i] = -1;
    int slots[8] = { 0, 3, 6, 8, 10, 11, 12, 14 };
    for (int i = 0; i < 8; i++) if (frand() < 0.72f) syn.motif[slots[i]] = rand() % 5;
}

static void SynthStep(void) {
    int st = syn.step, ch = syn.bar & 3;
    float I = syn.intensity;
    if (st == 0 && ch == 0 && (syn.bar % 8) == 0) MakeMotif();
    // bass: pulsing 8ths with octave jumps
    if ((st & 1) == 0) {
        int n = ROOTS[ch] + ((st % 8 == 6) ? 12 : 0);
        syn.bFreq = MidiHz((float)n); syn.bEnv = 1.0f; syn.bFenv = 1.0f;
    }
    // arp 16ths
    {
        static const int pat[16] = { 0, 1, 2, 3, 2, 1, 0, 1, 2, 3, 2, 1, 0, 2, 1, 3 };
        int k = pat[st];
        int n = (k == 3 ? CHORDS[ch][0] + 12 : CHORDS[ch][k]) + 12;
        syn.aFreq = MidiHz((float)n); syn.aEnv = 1.0f;
    }
    // lead (only when intense)
    if (I > 1.4f && syn.motif[st] >= 0) {
        int deg = syn.motif[st];
        int scale[5] = { CHORDS[ch][0], CHORDS[ch][1], CHORDS[ch][2], CHORDS[ch][0] + 12, CHORDS[ch][1] + 12 };
        syn.lTarget = MidiHz((float)scale[deg] + 12); if (syn.lEnv < 0.05f) syn.lFreq = syn.lTarget;
        syn.lEnv = 1.0f;
    }
    // drums
    if (I > 0.5f && (st % 4) == 0) { syn.kEnv = 1.0f; syn.kT = 0; }
    if (I > 1.4f && (st == 4 || st == 12)) syn.sEnv = 1.0f;
    if (I > 0.5f && (st % 4) == 2) { syn.hEnv = 1.0f; syn.hVol = 0.5f; }
    else if (I > 1.4f && (st & 1)) { syn.hEnv = 1.0f; syn.hVol = 0.22f; }
    // pad chord change on bar start
    if (st == 0) {
        for (int v = 0; v < 3; v++) {
            float f = MidiHz((float)CHORDS[ch][v]);
            syn.pFreq[v * 2] = f * 0.997f; syn.pFreq[v * 2 + 1] = f * 1.003f;
        }
    }
}

static void MusicCallback(void *buffer, unsigned int frames) {
    short *out = (short *)buffer;
    const double spStep = SR * 60.0 / 122.0 / 4.0;
    float vol = musVolume;
    for (unsigned int i = 0; i < frames; i++) {
        syn.intensity += (musTarget - syn.intensity) * 0.00002f;
        if (syn.stepPos <= 0) {
            SynthStep();
            syn.stepPos += spStep;
            syn.step = (syn.step + 1) & 15;
            if (syn.step == 0) syn.bar++;
        }
        syn.stepPos -= 1.0;
        float I = syn.intensity;

        // kick
        float kick = 0;
        if (syn.kEnv > 0.0005f) {
            float kf = 45 + 110 * expf(-syn.kT * 30); syn.kPh += kf / SR; syn.kT += 1.0f / SR;
            kick = sinf(syn.kPh * 2 * PI) * syn.kEnv; syn.kEnv *= 0.99975f;
        }
        float duck = 1.0f - 0.55f * syn.kEnv * (I > 0.5f ? 1 : 0);
        // snare
        float snare = 0;
        if (syn.sEnv > 0.0005f) { snare = (Noise() * 0.7f + sinf(syn.kPh * 4.2f) * 0.2f) * syn.sEnv; syn.sEnv *= 0.99955f; }
        // hats
        float hat = 0;
        if (syn.hEnv > 0.0005f) { float nz = Noise(); syn.hLp += 0.5f * (nz - syn.hLp); hat = (nz - syn.hLp) * syn.hEnv * syn.hVol; syn.hEnv *= 0.9985f; }
        // bass: detuned saw pair through 2-pole lowpass with envelope
        syn.bPh += syn.bFreq / SR;
        float bx = Saw(syn.bPh) * 0.7f + Sq(syn.bPh * 0.5f) * 0.3f;
        float cut = 180 + (400 + 900 * Clamp(I, 0, 2) * 0.5f) * syn.bFenv;
        float a = LpA(cut); syn.bLp1 += a * (bx - syn.bLp1); syn.bLp2 += a * (syn.bLp1 - syn.bLp2);
        float bass = syn.bLp2 * syn.bEnv * 0.55f;
        syn.bEnv *= 0.99988f; syn.bFenv *= 0.9994f;
        // arp: pulse wave
        syn.aPh += syn.aFreq / SR;
        float arp = (fmodf(syn.aPh, 1.0f) < 0.3f ? 1.0f : -1.0f) * syn.aEnv * (0.10f + 0.05f * Clamp(I, 0, 1));
        syn.aEnv *= 0.99965f;
        // lead with glide + vibrato
        float lead = 0;
        if (syn.lEnv > 0.001f) {
            syn.lFreq += (syn.lTarget - syn.lFreq) * 0.003f; syn.lVib += 5.5f / SR;
            syn.lPh += syn.lFreq * (1.0f + 0.006f * sinf(syn.lVib * 2 * PI)) / SR;
            lead = (Saw(syn.lPh) * 0.5f + Sq(syn.lPh) * 0.3f) * syn.lEnv * 0.13f * Clamp(I - 1.4f, 0, 0.6f) / 0.6f;
            syn.lEnv *= 0.99992f;
        }
        // pad: 6 saws, stereo split, lowpassed
        float pl = 0, pr = 0;
        for (int v = 0; v < 6; v++) { syn.pPh[v] += syn.pFreq[v] / SR; float s = Saw(syn.pPh[v]); if (v & 1) pr += s; else pl += s; }
        float pa = LpA(700 + 700 * Clamp(I, 0, 2));
        syn.pLpL += pa * (pl - syn.pLpL); syn.pLpR += pa * (pr - syn.pLpR);
        syn.pLp2L += pa * (syn.pLpL - syn.pLp2L); syn.pLp2R += pa * (syn.pLpR - syn.pLp2R);
        float padL = syn.pLp2L * 0.06f, padR = syn.pLp2R * 0.06f;

        // ping-pong delay on arp + lead
        float send = arp + lead;
        float dL = syn.dl[syn.dPos], dR = syn.dr[syn.dPos];
        syn.dl[syn.dPos] = send + dR * 0.42f;
        syn.dr[syn.dPos] = dL * 0.42f;
        syn.dPos = (syn.dPos + 1) % syn.dLen;

        float L = kick * 0.75f + snare * 0.32f + hat * 0.35f + (bass + padL) * duck + arp * 0.8f + lead + dL * 0.45f;
        float R = kick * 0.75f + snare * 0.32f + hat * 0.35f + (bass + padR) * duck + arp * 0.6f + lead + dR * 0.45f;
        L = tanhf(L * 0.9f) * vol; R = tanhf(R * 0.9f) * vol;
        out[i * 2] = (short)(L * 30000); out[i * 2 + 1] = (short)(R * 30000);
    }
}

static void SynthInit(void) {
    memset(&syn, 0, sizeof(syn));
    syn.dLen = (int)(SR * 60.0 / 122.0 / 4.0 * 3);
    syn.dl = (float *)MemAlloc(syn.dLen * sizeof(float));
    syn.dr = (float *)MemAlloc(syn.dLen * sizeof(float));
    for (int v = 0; v < 6; v++) syn.pFreq[v] = MidiHz((float)CHORDS[0][v / 2]) * ((v & 1) ? 1.003f : 0.997f);
    MakeMotif();
}

// Recording mode: no audio device, everything is mixed offline into a WAV at the end
static void AudioInitRecord(int maxFrames) {
    recAudio = true;
    for (int i = 0; i < SFX_COUNT; i++) GenSfx(i);
    SynthInit();
    recIntensity = (float *)calloc(maxFrames + 1, sizeof(float));
}

static void AudioRecordFrame(int frame, float intensity) { recFrame = frame; recIntensity[frame] = intensity; }

static void AudioWriteWav(const char *path, int frames) {
    int spf = SR / 60, total = frames * spf;
    float *L = (float *)calloc(total, sizeof(float)), *R = (float *)calloc(total, sizeof(float));
    short tmp[2 * 735];
    musVolume = 0.55f * (S.musicVol / 10.0f);
    for (int f = 0; f < frames; f++) {
        musTarget = recIntensity[f];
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

static void AudioUpdate(void) {
    if (!audioOk) return;
    musVolume = 0.55f * (S.musicVol / 10.0f);
    musTarget = A.musicIntensity;
}
