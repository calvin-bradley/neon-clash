// NEON CLASH - rendering resources, post-processing, spring grid, particles and effects

#include "font_orbitron.h"
#include "font_rajdhani.h"

static Texture2D atlas;              // left 64x64: soft glow, right: solid white block
static Rectangle GLOW_SRC = { 0, 0, 64, 64 };
static Font fTitle, fUI, fBig;
static RenderTexture2D rtScene, rtHalfA, rtHalfB, rtQuarA, rtQuarB, rtEighA, rtEighB;
static Shader shBright, shBlur, shComp;
static int locBrightTexel, locBrightThr, locBlurDir, locCompB1, locCompB2, locCompB3, locCompBloom,
           locCompAberr, locCompFlash, locCompScan, locCompWaves, locCompAspect, locCompTime, locCompRes;
static int rtW, rtH;
static const Vector2 SHIP_PTS[4] = { { 26, 0 }, { -16, -17 }, { -8, 0 }, { -16, 17 } };
static float SOLID_U = 0.6875f, SOLID_V = 0.375f;   // centre of the solid block in the atlas

// Thick line drawn as a textured quad from the same atlas as the glow sprites, so lines and
// sprites share one primitive type and one texture and batch into very few draw calls.
static inline void QLine(Vector2 a, Vector2 b, float thick, Color c) {
    float dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
    if (l2 < 1e-6f || c.a == 0) return;
    float s = thick * 0.5f / sqrtf(l2), nx = -dy * s, ny = dx * s;
    rlCheckRenderBatchLimit(4);
    rlSetTexture(atlas.id);
    rlBegin(RL_QUADS);
    rlColor4ub(c.r, c.g, c.b, c.a);
    rlTexCoord2f(SOLID_U, SOLID_V);
    rlVertex2f(a.x - nx, a.y - ny);
    rlVertex2f(a.x + nx, a.y + ny);
    rlVertex2f(b.x + nx, b.y + ny);
    rlVertex2f(b.x - nx, b.y - ny);
    rlEnd();
}

// Filled disc as a fan of quads (keeps everything on the quad path)
static void QDisc(Vector2 p, float r, Color c, int segs) {
    rlCheckRenderBatchLimit(segs * 4);
    rlSetTexture(atlas.id);
    rlBegin(RL_QUADS);
    rlColor4ub(c.r, c.g, c.b, c.a);
    rlTexCoord2f(SOLID_U, SOLID_V);
    for (int i = 0; i < segs; i++) {
        float a0 = i * 2 * PI / segs, a1 = (i + 1) * 2 * PI / segs;
        rlVertex2f(p.x, p.y);
        rlVertex2f(p.x + cosf(a1) * r, p.y + sinf(a1) * r);
        rlVertex2f(p.x + cosf(a0) * r, p.y + sinf(a0) * r);
        rlVertex2f(p.x, p.y);
    }
    rlEnd();
}
static inline void QDiscV(Vector2 p, float r, Color c) { QDisc(p, r, c, 24); }

#ifdef NC_GL33   // desktop OpenGL 3.3 (Windows build): same shaders, GLSL 330 spellings
#define GLSL_HEAD "#version 330\n#define texture2D texture\nout vec4 nc_FragColor;\n#define gl_FragColor nc_FragColor\n" \
                  "in vec2 fragTexCoord;\nin vec4 fragColor;\nuniform sampler2D texture0;\n"
#else
#define GLSL_HEAD "#version 100\n#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#else\nprecision mediump float;\n#endif\n" \
                  "varying vec2 fragTexCoord;\nvarying vec4 fragColor;\nuniform sampler2D texture0;\n"
#endif

static const char *FS_BRIGHT = GLSL_HEAD
    "uniform vec2 texel;\nuniform float threshold;\n"
    "void main(){\n"
    "  vec3 c = texture2D(texture0, fragTexCoord + texel*vec2(-0.5,-0.5)).rgb;\n"
    "  c += texture2D(texture0, fragTexCoord + texel*vec2( 0.5,-0.5)).rgb;\n"
    "  c += texture2D(texture0, fragTexCoord + texel*vec2(-0.5, 0.5)).rgb;\n"
    "  c += texture2D(texture0, fragTexCoord + texel*vec2( 0.5, 0.5)).rgb;\n"
    "  c *= 0.25;\n"
    "  float l = max(c.r, max(c.g, c.b));\n"
    "  float k = smoothstep(threshold, threshold + 0.35, l);\n"
    "  gl_FragColor = vec4(c * k, 1.0);\n"
    "}\n";

static const char *FS_BLUR = GLSL_HEAD
    "uniform vec2 dir;\n"
    "void main(){\n"
    "  vec3 c = texture2D(texture0, fragTexCoord).rgb * 0.2270270270;\n"
    "  c += texture2D(texture0, fragTexCoord + dir*1.3846153846).rgb * 0.3162162162;\n"
    "  c += texture2D(texture0, fragTexCoord - dir*1.3846153846).rgb * 0.3162162162;\n"
    "  c += texture2D(texture0, fragTexCoord + dir*3.2307692308).rgb * 0.0702702703;\n"
    "  c += texture2D(texture0, fragTexCoord - dir*3.2307692308).rgb * 0.0702702703;\n"
    "  gl_FragColor = vec4(c, 1.0);\n"
    "}\n";

static const char *FS_COMP = GLSL_HEAD
    "uniform sampler2D bloom1;\nuniform sampler2D bloom2;\nuniform sampler2D bloom3;\n"
    "uniform float bloomStr;\nuniform float aberr;\nuniform vec3 flash;\nuniform float scan;\n"
    "uniform vec4 waves[4];\nuniform float aspect;\nuniform float time;\nuniform vec2 res;\n"
    "void main(){\n"
    "  vec2 uv = fragTexCoord;\n"
    "  for (int i = 0; i < 4; i++) {\n"
    "    vec4 w = waves[i];\n"
    "    if (w.w > 0.001) {\n"
    "      vec2 d = uv - w.xy; d.x *= aspect;\n"
    "      float dist = length(d);\n"
    "      float diff = dist - w.z;\n"
    "      float ring = exp(-diff*diff*900.0);\n"
    "      vec2 n = d / max(dist, 0.0001); n.x /= aspect;\n"
    "      uv -= n * ring * w.w * 0.035;\n"
    "    }\n"
    "  }\n"
    "  vec2 cc = uv - 0.5;\n"
    "  vec2 off = cc * (aberr + 0.0025) * (0.5 + length(cc) * 2.0);\n"
    "  vec3 col;\n"
    "  col.r = texture2D(texture0, uv + off).r;\n"
    "  col.g = texture2D(texture0, uv).g;\n"
    "  col.b = texture2D(texture0, uv - off).b;\n"
    "  vec3 b = texture2D(bloom1, uv).rgb * 0.9 + texture2D(bloom2, uv).rgb * 1.1 + texture2D(bloom3, uv).rgb * 1.4;\n"
    "  col += b * bloomStr;\n"
    "  col += flash;\n"
    "  col *= 1.0 - dot(cc, cc) * 0.75;\n"
    "  float sl = 0.5 + 0.5 * sin(gl_FragCoord.y * 3.14159);\n"
    "  col *= 1.0 - scan * 0.22 * sl;\n"
    "  col = col / (1.0 + max(col - 1.0, 0.0) * 0.6);\n"
    "  gl_FragColor = vec4(col, 1.0);\n"
    "}\n";

static RenderTexture2D MakeRT(int w, int h) {
    RenderTexture2D rt = LoadRenderTexture(w, h);
    SetTextureFilter(rt.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(rt.texture, TEXTURE_WRAP_CLAMP);
    return rt;
}

static void FreeTargets(void) {
    if (rtScene.id) { UnloadRenderTexture(rtScene); UnloadRenderTexture(rtHalfA); UnloadRenderTexture(rtHalfB);
        UnloadRenderTexture(rtQuarA); UnloadRenderTexture(rtQuarB); UnloadRenderTexture(rtEighA); UnloadRenderTexture(rtEighB); }
}

static void MakeTargets(void) {
    FreeTargets();
    float sc[5] = { 1.0f, 1.0f, 0.85f, 0.75f, 0.5f };
    A.renderScale = S.scale == 0 ? A.autoScale : sc[S.scale];
    if (A.renderScale <= 0) A.renderScale = 1.0f;
    rtW = (int)(VW * A.renderScale); rtH = (int)(VH * A.renderScale);
    rtScene = MakeRT(rtW, rtH);
    rtHalfA = MakeRT(rtW / 2, rtH / 2); rtHalfB = MakeRT(rtW / 2, rtH / 2);
    rtQuarA = MakeRT(rtW / 4, rtH / 4); rtQuarB = MakeRT(rtW / 4, rtH / 4);
    rtEighA = MakeRT(rtW / 8, rtH / 8); rtEighB = MakeRT(rtW / 8, rtH / 8);
    RenderTexture2D all[6] = { rtHalfA, rtHalfB, rtQuarA, rtQuarB, rtEighA, rtEighB };
    for (int i = 0; i < 6; i++) { BeginTextureMode(all[i]); ClearBackground(BLACK); EndTextureMode(); }
}

static void FxInitResources(void) {
    // atlas: glow sprite + solid block used as the shapes texture (so lines and sprites batch together)
    Image img = GenImageColor(128, 64, BLANK);
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
        float dx = (x + 0.5f - 32) / 32.0f, dy = (y + 0.5f - 32) / 32.0f;
        float r = sqrtf(dx * dx + dy * dy);
        float a = r >= 1 ? 0 : powf(1 - r, 2.2f);
        a = a * 0.85f + (r < 0.18f ? (0.18f - r) / 0.18f * 0.15f : 0);
        ImageDrawPixel(&img, x, y, (Color){ 255, 255, 255, (unsigned char)(Clamp(a, 0, 1) * 255) });
    }
    ImageDrawRectangle(&img, 72, 8, 32, 32, WHITE);
    atlas = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(atlas, TEXTURE_FILTER_BILINEAR);
    SetShapesTexture(atlas, (Rectangle){ 80, 16, 16, 16 });

    fTitle = LoadFontFromMemory(".ttf", orbitron_ttf, orbitron_ttf_len, 150, NULL, 0);
    fBig   = LoadFontFromMemory(".ttf", rajdhani_ttf, rajdhani_ttf_len, 110, NULL, 0);
    fUI    = LoadFontFromMemory(".ttf", rajdhani_ttf, rajdhani_ttf_len, 52, NULL, 0);
    SetTextureFilter(fTitle.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureFilter(fBig.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureFilter(fUI.texture, TEXTURE_FILTER_BILINEAR);

    shBright = LoadShaderFromMemory(NULL, FS_BRIGHT);
    shBlur   = LoadShaderFromMemory(NULL, FS_BLUR);
    shComp   = LoadShaderFromMemory(NULL, FS_COMP);
    locBrightTexel = GetShaderLocation(shBright, "texel");
    locBrightThr   = GetShaderLocation(shBright, "threshold");
    locBlurDir     = GetShaderLocation(shBlur, "dir");
    locCompB1 = GetShaderLocation(shComp, "bloom1");
    locCompB2 = GetShaderLocation(shComp, "bloom2");
    locCompB3 = GetShaderLocation(shComp, "bloom3");
    locCompBloom = GetShaderLocation(shComp, "bloomStr");
    locCompAberr = GetShaderLocation(shComp, "aberr");
    locCompFlash = GetShaderLocation(shComp, "flash");
    locCompScan  = GetShaderLocation(shComp, "scan");
    locCompWaves = GetShaderLocation(shComp, "waves");
    locCompAspect = GetShaderLocation(shComp, "aspect");
    locCompTime  = GetShaderLocation(shComp, "time");
    locCompRes   = GetShaderLocation(shComp, "res");
    MakeTargets();
}

//------------------------------------------------------------------ text helpers
static void Txt(Font f, const char *s, float x, float y, float size, Color c, int align) {
    Vector2 m = MeasureTextEx(f, s, size, size * 0.02f);
    float ox = align == 0 ? 0 : (align == 1 ? m.x * 0.5f : m.x);
    DrawTextEx(f, s, V2(roundf(x - ox), roundf(y - m.y * 0.5f)), size, size * 0.02f, c);
}
static void TxtC(Font f, const char *s, float x, float y, float size, Color c) { Txt(f, s, x, y, size, c, 1); }
static float TxtW(Font f, const char *s, float size) { return MeasureTextEx(f, s, size, size * 0.02f).x; }

// glow sprite
static void Glow(Vector2 p, float size, Color c) {
    DrawTexturePro(atlas, GLOW_SRC, (Rectangle){ p.x, p.y, size, size }, V2(size * 0.5f, size * 0.5f), 0, c);
}

static void PolyLine(const Vector2 *pts, int n, Vector2 pos, float ang, float scale, float thick, Color c, bool closed) {
    float cs = cosf(ang), sn = sinf(ang);
    Vector2 prev = { 0 }, first = { 0 };
    for (int i = 0; i < n + (closed ? 1 : 0); i++) {
        Vector2 q = pts[i % n];
        Vector2 w = { pos.x + (q.x * cs - q.y * sn) * scale, pos.y + (q.x * sn + q.y * cs) * scale };
        if (i == 0) first = w; else QLine(prev, w, thick, c);
        prev = w;
    }
    (void)first;
}

static void NeonPoly(const Vector2 *pts, int n, Vector2 pos, float ang, float scale, Color c, float bright) {
    PolyLine(pts, n, pos, ang, scale, 7.0f, ColA(c, 0.25f * bright), true);
    PolyLine(pts, n, pos, ang, scale, 3.2f, ColA(c, bright), true);
    PolyLine(pts, n, pos, ang, scale, 1.3f, ColA(ColLerp(c, WHITE, 0.7f), bright), true);
}

static void NeonCircle(Vector2 p, float r, Color c, float bright, int segs) {
    Vector2 pts[48];
    if (segs > 48) segs = 48;
    for (int i = 0; i < segs; i++) pts[i] = VAng(i * 2 * PI / segs, r);
    NeonPoly(pts, segs, p, 0, 1, c, bright);
}

//------------------------------------------------------------------ spring grid (Geometry Wars style)
#define GX 64
#define GY 32
typedef struct { Vector2 pos, vel, rest; float heat; } GPoint;
static GPoint grid[GY][GX];
static float gsx, gsy;
static Color gridHeatCol = { 255, 80, 200, 255 };

static void GridInit(void) {
    gsx = (AR - AL) / (GX - 1); gsy = (AB - AT) / (GY - 1);
    for (int j = 0; j < GY; j++) for (int i = 0; i < GX; i++) {
        GPoint *g = &grid[j][i];
        g->rest = V2(AL + i * gsx, AT + j * gsy); g->pos = g->rest; g->vel = V2(0, 0); g->heat = 0;
    }
}

static void GridSpring(GPoint *a, GPoint *b, float restLen) {
    Vector2 d = Vector2Subtract(b->pos, a->pos);
    float len = Vector2Length(d);
    if (len <= restLen || len < 0.0001f) return;
    Vector2 n = Vector2Scale(d, 1.0f / len);
    Vector2 dv = Vector2Subtract(b->vel, a->vel);
    float f = (len - restLen) * 0.24f + Vector2DotProduct(dv, n) * 0.05f;
    a->vel = Vector2Add(a->vel, Vector2Scale(n, f));
    b->vel = Vector2Subtract(b->vel, Vector2Scale(n, f));
}

static void GridUpdate(float ts) {
    if (ts <= 0) return;
    for (int j = 0; j < GY; j++) for (int i = 0; i < GX; i++) {
        if (i + 1 < GX) GridSpring(&grid[j][i], &grid[j][i + 1], gsx * 0.98f);
        if (j + 1 < GY) GridSpring(&grid[j][i], &grid[j + 1][i], gsy * 0.98f);
    }
    float damp = powf(0.91f, ts);
    for (int j = 0; j < GY; j++) for (int i = 0; i < GX; i++) {
        GPoint *g = &grid[j][i];
        if (i == 0 || j == 0 || i == GX - 1 || j == GY - 1) { g->pos = g->rest; g->vel = V2(0, 0); continue; }
        Vector2 toRest = Vector2Subtract(g->rest, g->pos);
        g->vel = Vector2Add(g->vel, Vector2Scale(toRest, 0.018f * ts));
        g->pos = Vector2Add(g->pos, Vector2Scale(g->vel, ts));
        g->vel = Vector2Scale(g->vel, damp);
        g->heat *= powf(0.95f, ts);
    }
}

// positive force pushes out, negative pulls in
static void GridForceH(Vector2 p, float force, float radius, float heatK) {
    int i0 = (int)((p.x - radius - AL) / gsx), i1 = (int)((p.x + radius - AL) / gsx) + 1;
    int j0 = (int)((p.y - radius - AT) / gsy), j1 = (int)((p.y + radius - AT) / gsy) + 1;
    if (i0 < 1) i0 = 1; if (j0 < 1) j0 = 1; if (i1 > GX - 2) i1 = GX - 2; if (j1 > GY - 2) j1 = GY - 2;
    float r2 = radius * radius;
    for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) {
        GPoint *g = &grid[j][i];
        Vector2 d = Vector2Subtract(g->pos, p);
        float d2 = d.x * d.x + d.y * d.y;
        if (d2 > r2) continue;
        float dist = sqrtf(d2) + 0.001f;
        float k = 1.0f - dist / radius;
        g->vel = Vector2Add(g->vel, Vector2Scale(d, force * k / dist));
        g->heat += fabsf(force) * k * 0.06f * heatK;
    }
}

static void GridForce(Vector2 p, float force, float radius) { GridForceH(p, force, radius, 1.0f); }

static void GridDraw(Color base, float alpha) {
    // horizontal
    for (int j = 0; j < GY; j++) {
        bool major = (j % 4) == 0;
        float th = major ? 2.4f : 1.3f;
        for (int i = 0; i < GX - 1; i++) {
            GPoint *a = &grid[j][i], *b = &grid[j][i + 1];
            float h = Clamp((a->heat + b->heat) * 0.5f, 0, 1);
            Color c = ColLerp(base, gridHeatCol, h);
            c = ColA(c, (major ? 0.55f : 0.28f) * alpha + h * 0.6f);
            QLine(a->pos, b->pos, th + h * 2, c);
        }
    }
    for (int i = 0; i < GX; i++) {
        bool major = (i % 4) == 0;
        float th = major ? 2.4f : 1.3f;
        for (int j = 0; j < GY - 1; j++) {
            GPoint *a = &grid[j][i], *b = &grid[j + 1][i];
            float h = Clamp((a->heat + b->heat) * 0.5f, 0, 1);
            Color c = ColLerp(base, gridHeatCol, h);
            c = ColA(c, (major ? 0.55f : 0.28f) * alpha + h * 0.6f);
            QLine(a->pos, b->pos, th + h * 2, c);
        }
    }
}

//------------------------------------------------------------------ particles
static Particle parts[MAX_PARTICLES];
static int partNext = 0;
static Ring rings[MAX_RINGS];
static Beam beams[MAX_BEAMS];
static FText texts[MAX_TEXTS];

static Particle *Emit(int kind, Vector2 pos, Vector2 vel, float life, float size, Color col, float drag) {
    Particle *p = &parts[partNext]; partNext = (partNext + 1) % MAX_PARTICLES;
    p->active = 1; p->kind = (unsigned char)kind; p->pos = pos; p->vel = vel; p->life = p->maxLife = life;
    p->size = size; p->col = col; p->drag = drag; p->rot = frange(0, 2 * PI); p->rotV = frange(-10, 10);
    return p;
}

static void Burst(Vector2 pos, int n, float speedMin, float speedMax, Color col, float lifeMax, int kind) {
    for (int i = 0; i < n; i++) {
        float a = frange(0, 2 * PI), s = frange(speedMin, speedMax);
        Color c = frand() < 0.25f ? ColLerp(col, WHITE, 0.6f) : col;
        Emit(kind, pos, VAng(a, s), frange(lifeMax * 0.4f, lifeMax), kind == PK_DOT ? frange(10, 26) : frange(2, 4), c, frange(2.0f, 4.0f));
    }
}

static void Explosion(Vector2 pos, Color col, float scale) {
    Burst(pos, (int)(70 * scale), 200, 900 * scale, col, 1.0f, PK_SPARK);
    Burst(pos, (int)(30 * scale), 50, 400 * scale, col, 0.9f, PK_DOT);
    for (int i = 0; i < (int)(10 * scale); i++)
        Emit(PK_SHARD, pos, VAng(frange(0, 2 * PI), frange(100, 450) * scale), frange(0.6f, 1.4f), frange(10, 24), col, 1.5f);
    Emit(PK_DOT, pos, V2(0, 0), 0.25f, 260 * scale, ColLerp(col, WHITE, 0.5f), 0);
}

static void AddRing(Vector2 pos, float maxR, float life, float width, Color col) {
    for (int i = 0; i < MAX_RINGS; i++) if (!rings[i].active) {
        rings[i] = (Ring){ true, pos, 0, maxR, life, life, width, col }; return;
    }
}

static void AddText(Vector2 pos, const char *s, Color col, float size, float life) {
    for (int i = 0; i < MAX_TEXTS; i++) if (!texts[i].active) {
        FText *t = &texts[i];
        t->active = true; t->pos = pos; t->vel = V2(0, -70); t->life = t->maxLife = life; t->size = size; t->col = col;
        snprintf(t->txt, sizeof(t->txt), "%s", s);
        return;
    }
}

static void AddBeam(Vector2 *pts, int n, Color col, float width) {
    for (int i = 0; i < MAX_BEAMS; i++) if (!beams[i].active) {
        Beam *b = &beams[i]; b->active = true; b->n = n > 6 ? 6 : n;
        for (int k = 0; k < b->n; k++) b->pts[k] = pts[k];
        b->life = b->maxLife = 0.45f; b->col = col; b->width = width;
        return;
    }
}

static void AddShock(Vector2 pos, float strength, float dur) {
    int best = 0; float bt = -1;
    for (int i = 0; i < MAX_WAVES_FX; i++) {
        if (!W.shock[i].active) { best = i; break; }
        if (W.shock[i].t > bt) { bt = W.shock[i].t; best = i; }
    }
    W.shock[best] = (ShockFx){ true, pos, 0, dur, strength };
}

static void Shake(float amount) { W.trauma = Clamp(W.trauma + amount, 0, 1); }

static void FxUpdate(float dt, float realDt) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        Particle *p = &parts[i];
        if (!p->active) continue;
        p->life -= dt;
        if (p->life <= 0) { p->active = 0; continue; }
        float d = expf(-p->drag * dt);
        p->vel = Vector2Scale(p->vel, d);
        p->pos = Vector2Add(p->pos, Vector2Scale(p->vel, dt));
        p->rot += p->rotV * dt;
        if (p->kind == PK_SPARK || p->kind == PK_SHARD) {
            if (p->pos.x < AL) { p->pos.x = AL; p->vel.x = -p->vel.x * 0.5f; }
            if (p->pos.x > AR) { p->pos.x = AR; p->vel.x = -p->vel.x * 0.5f; }
            if (p->pos.y < AT) { p->pos.y = AT; p->vel.y = -p->vel.y * 0.5f; }
            if (p->pos.y > AB) { p->pos.y = AB; p->vel.y = -p->vel.y * 0.5f; }
        }
    }
    for (int i = 0; i < MAX_RINGS; i++) if (rings[i].active) {
        Ring *r = &rings[i]; r->life -= dt; if (r->life <= 0) { r->active = false; continue; }
        float t = 1 - r->life / r->maxLife; r->r = r->maxR * (1 - (1 - t) * (1 - t) * (1 - t));
    }
    for (int i = 0; i < MAX_BEAMS; i++) if (beams[i].active) { beams[i].life -= dt; if (beams[i].life <= 0) beams[i].active = false; }
    for (int i = 0; i < MAX_TEXTS; i++) if (texts[i].active) {
        FText *t = &texts[i]; t->life -= realDt; if (t->life <= 0) { t->active = false; continue; }
        t->pos = Vector2Add(t->pos, Vector2Scale(t->vel, realDt)); t->vel = Vector2Scale(t->vel, expf(-3 * realDt));
    }
    for (int i = 0; i < MAX_WAVES_FX; i++) if (W.shock[i].active) {
        W.shock[i].t += realDt / W.shock[i].dur; if (W.shock[i].t >= 1) W.shock[i].active = false;
    }
}

static void FxDraw(void) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        Particle *p = &parts[i];
        if (!p->active) continue;
        float k = p->life / p->maxLife;
        switch (p->kind) {
            case PK_DOT: Glow(p->pos, p->size * (0.4f + 0.6f * k), ColA(p->col, k)); break;
            case PK_SMOKE: Glow(p->pos, p->size * (1.6f - 0.6f * k), ColA(p->col, k * 0.35f)); break;
            case PK_SPARK: {
                float sp = Vector2Length(p->vel);
                Vector2 tail = Vector2Subtract(p->pos, Vector2Scale(p->vel, Clamp(0.03f, 0, 1) * (sp > 1 ? 1 : 0)));
                QLine(tail, p->pos, p->size * (0.4f + k), ColA(p->col, k));
            } break;
            case PK_SHARD: {
                Vector2 h = VAng(p->rot, p->size * 0.5f);
                QLine(Vector2Subtract(p->pos, h), Vector2Add(p->pos, h), 2.5f, ColA(p->col, k));
            } break;
        }
    }
    for (int i = 0; i < MAX_RINGS; i++) if (rings[i].active) {
        Ring *r = &rings[i]; float k = r->life / r->maxLife;
        int segs = 40; Vector2 prev = Vector2Add(r->pos, V2(r->r, 0));
        for (int s = 1; s <= segs; s++) {
            Vector2 q = Vector2Add(r->pos, VAng(s * 2 * PI / segs, r->r));
            QLine(prev, q, r->width * k + 1, ColA(r->col, k));
            prev = q;
        }
    }
    for (int i = 0; i < MAX_BEAMS; i++) if (beams[i].active) {
        Beam *b = &beams[i]; float k = b->life / b->maxLife;
        for (int s = 0; s < b->n - 1; s++) {
            QLine(b->pts[s], b->pts[s + 1], b->width * 3 * k, ColA(b->col, 0.35f * k));
            QLine(b->pts[s], b->pts[s + 1], b->width * k, ColA(b->col, k));
            QLine(b->pts[s], b->pts[s + 1], b->width * 0.35f * k + 1, ColA(WHITE, k));
        }
    }
}

static void FxDrawTexts(void) {
    for (int i = 0; i < MAX_TEXTS; i++) if (texts[i].active) {
        FText *t = &texts[i]; float k = t->life / t->maxLife;
        float pop = k > 0.85f ? 1 + (k - 0.85f) * 3 : 1;
        TxtC(fUI, t->txt, t->pos.x, t->pos.y, t->size * pop, ColA(t->col, k < 0.3f ? k / 0.3f : 1));
    }
}

static void FxClear(void) {
    memset(parts, 0, sizeof(parts)); memset(rings, 0, sizeof(rings));
    memset(beams, 0, sizeof(beams)); memset(texts, 0, sizeof(texts));
}

//------------------------------------------------------------------ post-process
static void Blit(RenderTexture2D src, RenderTexture2D dst, Shader *sh) {
    BeginTextureMode(dst);
    if (sh) BeginShaderMode(*sh);
    DrawTexturePro(src.texture, (Rectangle){ 0, 0, (float)src.texture.width, -(float)src.texture.height },
                   (Rectangle){ 0, 0, (float)dst.texture.width, (float)dst.texture.height }, V2(0, 0), 0, WHITE);
    if (sh) EndShaderMode();
    EndTextureMode();
}

static void BlurPass(RenderTexture2D a, RenderTexture2D b) {
    float d[2] = { 1.0f / a.texture.width, 0 };
    SetShaderValue(shBlur, locBlurDir, d, SHADER_UNIFORM_VEC2);
    Blit(a, b, &shBlur);
    d[0] = 0; d[1] = 1.0f / a.texture.height;
    SetShaderValue(shBlur, locBlurDir, d, SHADER_UNIFORM_VEC2);
    Blit(b, a, &shBlur);
}

static void PostProcess(void) {
    if (S.bloom > 0) {
        float texel[2] = { 1.0f / rtW, 1.0f / rtH }, thr = 0.42f;
        SetShaderValue(shBright, locBrightTexel, texel, SHADER_UNIFORM_VEC2);
        SetShaderValue(shBright, locBrightThr, &thr, SHADER_UNIFORM_FLOAT);
        Blit(rtScene, rtHalfA, &shBright);
        if (S.bloom >= 2) BlurPass(rtHalfA, rtHalfB);
        Blit(rtHalfA, rtQuarA, NULL);
        if (S.bloom < 2) { BeginTextureMode(rtHalfA); ClearBackground(BLACK); EndTextureMode(); }
        BlurPass(rtQuarA, rtQuarB);
        Blit(rtQuarA, rtEighA, NULL);
        BlurPass(rtEighA, rtEighB);
        BlurPass(rtEighA, rtEighB);
    }
}

static void Composite(int winW, int winH) {
    float scale = fminf((float)winW / VW, (float)winH / VH);
    float dw = VW * scale, dh = VH * scale;
    Rectangle dst = { (winW - dw) * 0.5f, (winH - dh) * 0.5f, dw, dh };
    float bloomStr = S.bloom == 0 ? 0.0f : (S.bloom == 1 ? 0.9f : 1.0f);
    float aspect = (float)VW / VH, scan = (float)S.scanlines, tm = A.t;
    float flash[3] = { W.flashC.r / 255.0f * W.flashA, W.flashC.g / 255.0f * W.flashA, W.flashC.b / 255.0f * W.flashA };
    float waves[16] = { 0 };
    for (int i = 0; i < MAX_WAVES_FX; i++) if (W.shock[i].active) {
        ShockFx *s = &W.shock[i];
        waves[i * 4 + 0] = s->pos.x / VW; waves[i * 4 + 1] = 1.0f - s->pos.y / VH;
        waves[i * 4 + 2] = s->t * 0.55f; waves[i * 4 + 3] = s->strength * (1 - s->t);
    }
    float res[2] = { dw, dh };
    BeginShaderMode(shComp);
    SetShaderValue(shComp, locCompBloom, &bloomStr, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shComp, locCompAberr, &W.aberr, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shComp, locCompFlash, flash, SHADER_UNIFORM_VEC3);
    SetShaderValue(shComp, locCompScan, &scan, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shComp, locCompAspect, &aspect, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shComp, locCompTime, &tm, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shComp, locCompRes, res, SHADER_UNIFORM_VEC2);
    SetShaderValueV(shComp, locCompWaves, waves, SHADER_UNIFORM_VEC4, 4);
    SetShaderValueTexture(shComp, locCompB1, rtHalfA.texture);
    SetShaderValueTexture(shComp, locCompB2, rtQuarA.texture);
    SetShaderValueTexture(shComp, locCompB3, rtEighA.texture);
    DrawTexturePro(rtScene.texture, (Rectangle){ 0, 0, (float)rtW, -(float)rtH }, dst, V2(0, 0), 0, WHITE);
    EndShaderMode();
}
