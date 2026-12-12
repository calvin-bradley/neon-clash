// NEON CLASH - simulation: arenas, players, weapons, power-ups, enemies, modes

#define NUM_ARENAS 7
static const char *ARENA_NAMES[NUM_ARENAS] = { "THE GRID", "CROSSFIRE", "BUNKERS", "SINGULARITY", "OPEN FIELD", "PISTONS", "ORBIT" };
static const Color ARENA_COL[NUM_ARENAS] = {
    { 40, 150, 255, 255 }, { 255, 140, 30, 255 }, { 60, 255, 140, 255 }, { 255, 40, 120, 255 }, { 150, 90, 255, 255 },
    { 255, 220, 40, 255 }, { 0, 255, 200, 255 } };

static const float E_R[E_COUNT]   = { 20, 18, 20, 27, 12, 22, 36, 22, 20, 64,   60, 72, 26, 42, 28, 48 };
static const float E_HP[E_COUNT]  = { 1, 1, 2, 4, 1, 3, 24, 4, 3, 380,          460, 300, 34, 46, 30, 60 };
static const int E_SCORE[E_COUNT] = { 50, 100, 150, 200, 40, 250, 750, 300, 350, 10000, 15000, 20000, 1000, 3000, 2000, 3000 };
static const Color E_COL[E_COUNT] = {
    { 70, 140, 255, 255 }, { 60, 255, 120, 255 }, { 190, 90, 255, 255 }, { 255, 150, 40, 255 },
    { 255, 200, 90, 255 }, { 255, 60, 60, 255 }, { 255, 40, 120, 255 },
    { 255, 120, 0, 255 }, { 255, 255, 255, 255 }, { 255, 30, 60, 255 },
    { 0, 220, 255, 255 }, { 120, 255, 60, 255 }, { 190, 255, 120, 255 }, { 255, 140, 40, 255 }, { 255, 80, 255, 255 }, { 255, 230, 60, 255 } };
static inline bool IsBoss(int t) { return t == E_BOSS || t == E_WARDEN || t == E_HYDRA; }
static inline bool IsMiniBoss(int t) { return t == E_BRUTE || t == E_TWIN || t == E_HIVE; }
static inline bool IsBig(int t) { return IsBoss(t) || IsMiniBoss(t) || t == E_POD; }   // no knockback, not cleared by respawns
static const char *BigName(int t) {
    switch (t) { case E_BOSS: return "OVERMIND"; case E_WARDEN: return "WARDEN"; case E_HYDRA: return "HYDRA";
                 case E_BRUTE: return "BRUTE"; case E_TWIN: return "TWIN"; case E_HIVE: return "HIVE"; default: return ""; } }
// bosses rotate every 10 waves: Overmind, Warden, Hydra, then round again tougher
static inline int BossForWave(int n) { static const int b[3] = { E_BOSS, E_WARDEN, E_HYDRA }; return b[(n / 10 - 1) % 3]; }
static inline int BossNumber(int n) { return n / 10; }

// co-op difficulty
typedef struct { float hp, hpWave, speed, spawn, heal, repair, revive, down, pts; int ships, eliteFrom; float elite, clearR; } CoopTune;
static const CoopTune COOP_TUNE[4] = {
    { 1.0f, 0.00f, 1.00f, 1.15f, 2.5f, 0.035f, 1.6f, 10, 0.75f, 2, 99, 0.00f, 260 },   // casual (the old v1.1 feel)
    { 1.0f, 0.05f, 1.08f, 0.90f, 3.5f, 0.025f, 2.2f,  8, 1.00f, 1,  6, 0.10f, 170 },   // normal
    { 1.2f, 0.08f, 1.18f, 0.75f, 5.0f, 0.015f, 2.6f,  7, 1.30f, 1,  4, 0.18f, 120 },   // hard
    { 1.5f, 0.11f, 1.30f, 0.62f, 7.0f, 0.010f, 3.0f,  6, 1.60f, 0,  2, 0.28f,  80 } }; // insane
static const char *DIFF_NAMES[4] = { "CASUAL", "NORMAL", "HARD", "INSANE" };
static const Color DIFF_COL[4] = { { 60, 255, 140, 255 }, { 40, 200, 255, 255 }, { 255, 160, 30, 255 }, { 255, 40, 80, 255 } };
static inline const CoopTune *CD(void) { return &COOP_TUNE[(int)Clamp(S.coopDiff, 0, 3)]; }
static inline bool BossWave(int n) { return n > 0 && n % 10 == 0; }
static inline bool SwarmWave(int n) { return n % 5 == 0 && !BossWave(n); }
// mini boss waves: 7, 13, 17, 23, 27 ... cycling Brute, Twins, Hive
static inline bool MiniWave(int n) { return n >= 7 && (n % 10 == 7 || n % 10 == 3); }
static inline int MiniForWave(int n) { static const int m[3] = { E_BRUTE, E_TWIN, E_HIVE }; return m[(n / 10 * 2 + (n % 10 == 7 ? 1 : 0) - 1) % 3]; }

static void AIThink(Player *p, float dt);   // ai.c
// coop.c
static Vector2 FlowDir(Vector2 pos);
static void CoopMapsUpdate(float dt, float realDt);
static void CoopBeginMapChange(void);
static void TetherUpdate(float dt);
static void DownedUpdate(Player *p, float dt);
static void DownPlayer(Player *v);
static void BuildCoopMap(int m, float rise);
static const char *CoopMapName(int m);
static void CreditScore(int k, long pts);
static void HockeyStep(float dt, float realDt);     // hockey.c
static void BreakoutStep(float dt, float realDt);   // breakout.c

//------------------------------------------------------------------ geometry helpers
static void AddWall(float x, float y, float w, float h) {
    if (W.nWalls < MAX_WALLS) {
        Wall *wl = &W.walls[W.nWalls++];
        memset(wl, 0, sizeof(*wl));
        wl->r = wl->base = (Rectangle){ x, y, w, h };
        wl->rise = 1;
    }
}
static inline bool WallSolid(const Wall *wl) { return wl->rise > 0.5f; }

static void AddMovingWall(float x, float y, float w, float h, int axis, float amp, float freq, float phase) {
    AddWall(x, y, w, h);
    Wall *wl = &W.walls[W.nWalls - 1];
    wl->moveAxis = axis; wl->moveAmp = amp; wl->moveFreq = freq; wl->movePhase = phase;
}

// block of size w x h travelling an ellipse (rx, ry) round the arena centre
static void AddOrbitWall(float w, float h, float rx, float ry, float freq, float phase) {
    AddWall(ACX - w / 2, ACY - h / 2, w, h);
    Wall *wl = &W.walls[W.nWalls - 1];
    wl->moveAxis = 2; wl->moveAmp = rx; wl->moveAmp2 = ry; wl->moveFreq = freq; wl->movePhase = phase;
}

static void BuildPistons(void) {
    for (int s = 0; s < 2; s++) {           // horizontal pistons from the left and right
        float ph = s ? PI : 0;
        AddMovingWall(AL + 240, ACY - 228, 320, 36, 0, 170, 0.16f, ph);
        AddMovingWall(AL + 240, ACY + 192, 320, 36, 0, 170, 0.16f, ph + PI);
        AddMovingWall(AR - 560, ACY - 228, 320, 36, 0, 170, 0.16f, ph + PI);
        AddMovingWall(AR - 560, ACY + 192, 320, 36, 0, 170, 0.16f, ph);
        break;
    }
    AddMovingWall(ACX - 18, AT + 180, 36, 160, 1, 120, 0.2f, 0);      // vertical pistons, top and bottom
    AddMovingWall(ACX - 18, AB - 340, 36, 160, 1, 120, 0.2f, 0);
}

static void BuildOrbit(void) {
    for (int i = 0; i < 4; i++) AddOrbitWall(80, 80, 300, 220, 0.07f, i * PI / 2);
    for (int i = 0; i < 6; i++) AddOrbitWall(56, 56, 640, 330, -0.045f, i * PI / 3 + 0.3f);
}

static void WallsUpdate(void) {
    for (int i = 0; i < W.nWalls; i++) {
        Wall *wl = &W.walls[i];
        if (wl->moveAmp <= 0) continue;
        float th = W.time * 2 * PI * wl->moveFreq + wl->movePhase;
        wl->r = wl->base;
        if (wl->moveAxis == 0) wl->r.x += sinf(th) * wl->moveAmp;
        else if (wl->moveAxis == 1) wl->r.y += sinf(th) * wl->moveAmp;
        else { wl->r.x = ACX + cosf(th) * wl->moveAmp - wl->base.width / 2; wl->r.y = ACY + sinf(th) * wl->moveAmp2 - wl->base.height / 2; }
    }
}

static void BuildArena(int a) {
    W.nWalls = 0; W.hasWell = false; W.arena = a; W.accent = ARENA_COL[a];
    switch (a) {
        case 0:
            for (int sx = -1; sx <= 1; sx += 2) for (int sy = -1; sy <= 1; sy += 2)
                AddWall(ACX + sx * 430 - 45, ACY + sy * 220 - 45, 90, 90);
            AddWall(ACX - 30, ACY - 30, 60, 60);
            break;
        case 1:
            AddWall(ACX - 220, ACY - 22, 440, 44);
            AddWall(ACX - 22, ACY - 190, 44, 380);
            for (int sx = -1; sx <= 1; sx += 2) for (int sy = -1; sy <= 1; sy += 2) {
                AddWall(ACX + sx * 600 - 110, ACY + sy * 300 - 18, 220, 36);
                AddWall(ACX + sx * 600 + (sx < 0 ? -110 : 74), ACY + sy * 300 + (sy < 0 ? 0 : -110), 36, 128);
            }
            break;
        case 2:
            AddWall(ACX - 560, ACY - 170, 40, 340);
            AddWall(ACX + 520, ACY - 170, 40, 340);
            AddWall(ACX - 35, AT + 100, 70, 160);
            AddWall(ACX - 35, AB - 260, 70, 160);
            AddWall(ACX - 300, ACY - 30, 60, 60);
            AddWall(ACX + 240, ACY - 30, 60, 60);
            break;
        case 3:
            W.hasWell = true;
            for (int sx = -1; sx <= 1; sx += 2) for (int sy = -1; sy <= 1; sy += 2)
                AddWall(ACX + sx * 500 - 35, ACY + sy * 260 - 35, 70, 70);
            break;
        case 5: BuildPistons(); break;
        case 6: BuildOrbit(); break;
        default: break;
    }
}

static bool CircleRect(Vector2 c, float r, Rectangle R, Vector2 *push, Vector2 *nrm) {
    float cx = Clamp(c.x, R.x, R.x + R.width), cy = Clamp(c.y, R.y, R.y + R.height);
    float dx = c.x - cx, dy = c.y - cy, d2 = dx * dx + dy * dy;
    if (d2 > r * r) return false;
    if (d2 > 1e-6f) {
        float d = sqrtf(d2);
        *nrm = V2(dx / d, dy / d); *push = Vector2Scale(*nrm, r - d);
    } else {
        float l = c.x - R.x, rr = R.x + R.width - c.x, t = c.y - R.y, b = R.y + R.height - c.y;
        float m = fminf(fminf(l, rr), fminf(t, b));
        if (m == l) { *nrm = V2(-1, 0); *push = V2(-(l + r), 0); }
        else if (m == rr) { *nrm = V2(1, 0); *push = V2(rr + r, 0); }
        else if (m == t) { *nrm = V2(0, -1); *push = V2(0, -(t + r)); }
        else { *nrm = V2(0, 1); *push = V2(0, b + r); }
    }
    return true;
}

// returns number of contacts; reflects velocity
static int CollideWorld(Vector2 *pos, Vector2 *vel, float r, float bounce) {
    int hits = 0;
    Vector2 push, n;
    for (int i = 0; i < W.nWalls; i++) {
        if (!WallSolid(&W.walls[i])) continue;
        if (CircleRect(*pos, r, W.walls[i].r, &push, &n)) {
            *pos = Vector2Add(*pos, push);
            float vn = Vector2DotProduct(*vel, n);
            if (vn < 0) *vel = Vector2Subtract(*vel, Vector2Scale(n, vn * (1 + bounce)));
            hits++;
        }
    }
    if (pos->x < AL + r) { pos->x = AL + r; if (vel->x < 0) vel->x = -vel->x * bounce; hits++; }
    if (pos->x > AR - r) { pos->x = AR - r; if (vel->x > 0) vel->x = -vel->x * bounce; hits++; }
    if (pos->y < AT + r) { pos->y = AT + r; if (vel->y < 0) vel->y = -vel->y * bounce; hits++; }
    if (pos->y > AB - r) { pos->y = AB - r; if (vel->y > 0) vel->y = -vel->y * bounce; hits++; }
    return hits;
}

static bool SegRect(Vector2 a, Vector2 b, Rectangle R) {
    Vector2 d = Vector2Subtract(b, a);
    float tmin = 0, tmax = 1;
    float lo[2] = { R.x, R.y }, hi[2] = { R.x + R.width, R.y + R.height }, o[2] = { a.x, a.y }, dd[2] = { d.x, d.y };
    for (int k = 0; k < 2; k++) {
        if (fabsf(dd[k]) < 1e-6f) { if (o[k] < lo[k] || o[k] > hi[k]) return false; }
        else {
            float t1 = (lo[k] - o[k]) / dd[k], t2 = (hi[k] - o[k]) / dd[k];
            if (t1 > t2) { float t = t1; t1 = t2; t2 = t; }
            if (t1 > tmin) tmin = t1; if (t2 < tmax) tmax = t2;
            if (tmin > tmax) return false;
        }
    }
    return true;
}

static bool LineOfSight(Vector2 a, Vector2 b) {
    for (int i = 0; i < W.nWalls; i++) if (WallSolid(&W.walls[i]) && SegRect(a, b, W.walls[i].r)) return false;
    return true;
}

static bool PointBlocked(Vector2 p, float margin) {
    if (p.x < AL + margin || p.x > AR - margin || p.y < AT + margin || p.y > AB - margin) return true;
    for (int i = 0; i < W.nWalls; i++) {
        if (W.walls[i].rise < 0.05f) continue;
        Rectangle r = W.walls[i].r;
        if (p.x > r.x - margin && p.x < r.x + r.width + margin && p.y > r.y - margin && p.y < r.y + r.height + margin) return true;
    }
    return false;
}

// ray (unit dir) against arena bounds and walls; returns distance and surface normal
static float Raycast(Vector2 o, Vector2 d, Vector2 *nrm) {
    float best = 1e9f; Vector2 bn = V2(0, 0);
    if (d.x > 1e-6f) { float t = (AR - o.x) / d.x; if (t < best) { best = t; bn = V2(-1, 0); } }
    if (d.x < -1e-6f) { float t = (AL - o.x) / d.x; if (t < best) { best = t; bn = V2(1, 0); } }
    if (d.y > 1e-6f) { float t = (AB - o.y) / d.y; if (t < best) { best = t; bn = V2(0, -1); } }
    if (d.y < -1e-6f) { float t = (AT - o.y) / d.y; if (t < best) { best = t; bn = V2(0, 1); } }
    for (int i = 0; i < W.nWalls; i++) {
        if (!WallSolid(&W.walls[i])) continue;
        Rectangle R = W.walls[i].r;
        float tx1, tx2, ty1, ty2;
        if (fabsf(d.x) < 1e-6f) { if (o.x < R.x || o.x > R.x + R.width) continue; tx1 = -1e9f; tx2 = 1e9f; }
        else { tx1 = (R.x - o.x) / d.x; tx2 = (R.x + R.width - o.x) / d.x; if (tx1 > tx2) { float t = tx1; tx1 = tx2; tx2 = t; } }
        if (fabsf(d.y) < 1e-6f) { if (o.y < R.y || o.y > R.y + R.height) continue; ty1 = -1e9f; ty2 = 1e9f; }
        else { ty1 = (R.y - o.y) / d.y; ty2 = (R.y + R.height - o.y) / d.y; if (ty1 > ty2) { float t = ty1; ty1 = ty2; ty2 = t; } }
        float tin = fmaxf(tx1, ty1), tout = fminf(tx2, ty2);
        if (tin <= tout && tin > 0.01f && tin < best) {
            best = tin;
            bn = (tx1 > ty1) ? V2(d.x > 0 ? -1.0f : 1.0f, 0) : V2(0, d.y > 0 ? -1.0f : 1.0f);
        }
    }
    *nrm = bn;
    return best;
}

static Vector2 RandomFreeSpot(float margin, float awayFromPlayers) {
    for (int tries = 0; tries < 200; tries++) {
        Vector2 p = V2(frange(AL + margin, AR - margin), frange(AT + margin, AB - margin));
        if (PointBlocked(p, margin)) continue;
        if (W.hasWell && Vector2Distance(p, V2(ACX, ACY)) < 220) continue;
        bool ok = true;
        for (int k = 0; k < 2; k++) if (W.pl[k].active && W.pl[k].alive && Vector2Distance(p, W.pl[k].pos) < awayFromPlayers) ok = false;
        if (ok) return p;
    }
    return V2(ACX, ACY - 250);
}

static Vector2 WellPos(void) { return V2(ACX, ACY); }

//------------------------------------------------------------------ juice
static void Kick(float shake, float stop, float aberr) {
    float sk[3] = { 0, 0.5f, 1.0f };
    Shake(shake * sk[S.shake]);
    if (stop > W.hitStop) W.hitStop = stop;
    W.aberr += aberr;
}
static void Flash(Color c, float a) { W.flashC = c; if (a > W.flashA) W.flashA = a; }
static void SlowMo(float scale, float dur) { W.timeScale = scale; W.slowT = dur; }

//------------------------------------------------------------------ players
static void PlayerTrailReset(Player *p) { for (int i = 0; i < TRAIL_LEN; i++) p->trail[i] = p->pos; }

static void SpawnPlayer(Player *p, Vector2 pos, float ang) {
    p->alive = true; p->pos = pos; p->vel = V2(0, 0); p->angle = ang; p->aimDir = VAng(ang, 1);
    p->hp = p->maxHp; p->dispHp = p->hp; p->invuln = (W.mode == MODE_COOP) ? 2.5f : 0.6f;
    p->dashT = 0; p->dashCD = 0; p->fireCD = 0.3f; p->weapon = W_BLASTER; p->weaponT = 0; p->shieldT = 0;
    p->spawnT = 0.5f; p->hitFlash = 0; p->stormTick = 0;
    int diff = p->ai.diff; memset(&p->ai, 0, sizeof(p->ai)); p->ai.diff = diff; p->ai.strafeDir = frand() < 0.5f ? -1 : 1; p->ai.aimAng = ang;
    PlayerTrailReset(p);
    AddRing(pos, 140, 0.6f, 6, p->col);
    Burst(pos, 30, 100, 500, p->col, 0.6f, PK_SPARK);
    GridForce(pos, 18, 220);
}

static void InitPlayer(Player *p, int idx, bool cpu, int dev, int diff) {
    memset(p, 0, sizeof(*p));
    p->active = true; p->idx = idx; p->cpu = cpu; p->dev = dev; p->col = idx == 0 ? C_P1 : C_P2;
    p->maxHp = 10; p->hp = 10; p->ai.diff = diff;
}

static void EmitShot(Player *p, Vector2 pos, Vector2 vel, float life, float r, float dmg, int kind, int bounces) {
    for (int i = 0; i < MAX_BULLETS; i++) if (!W.bullets[i].active) {
        Bullet *b = &W.bullets[i];
        b->active = true; b->pos = pos; b->vel = vel; b->life = life; b->radius = r; b->dmg = dmg;
        b->owner = p ? p->idx : 2; b->kind = kind; b->bounces = bounces; b->age = 0;
        b->col = p ? p->col : (Color){ 255, 90, 40, 255 };
        return;
    }
}

static void KillEnemy(Enemy *e, int killer);
static void HurtPlayer(Player *v, float dmg, Vector2 dir, int attacker);

static void FireRail(Player *p, Vector2 o, Vector2 d) {
    Vector2 pts[6]; int n = 0; pts[n++] = o;
    bool hitPl = false;
    bool hitEn[MAX_ENEMIES]; memset(hitEn, 0, sizeof(hitEn));
    for (int bounce = 0; bounce < 3; bounce++) {
        Vector2 nrm; float dist = Raycast(o, d, &nrm);
        Vector2 end = Vector2Add(o, Vector2Scale(d, dist));
        if (W.mode == MODE_VS) {
            Player *v = &W.pl[1 - p->idx];
            if (v->alive && !hitPl) {
                Vector2 rel = Vector2Subtract(v->pos, o);
                float t = Clamp(Vector2DotProduct(rel, d), 0, dist);
                if (Vector2Distance(v->pos, Vector2Add(o, Vector2Scale(d, t))) < PLAYER_R + 10) {
                    hitPl = true; HurtPlayer(v, 2.5f, d, p->idx);
                }
            }
        } else {
            for (int i = 0; i < MAX_ENEMIES; i++) {
                Enemy *e = &W.en[i];
                if (!e->active || e->spawnT > 0 || hitEn[i]) continue;
                Vector2 rel = Vector2Subtract(e->pos, o);
                float t = Clamp(Vector2DotProduct(rel, d), 0, dist);
                if (Vector2Distance(e->pos, Vector2Add(o, Vector2Scale(d, t))) < e->radius + 10) {
                    hitEn[i] = true; e->hp -= 4; e->hitFlash = 1; p->hits++;
                    if (e->hp <= 0) KillEnemy(e, p->idx);
                }
            }
        }
        pts[n++] = end;
        Burst(end, 14, 150, 600, p->col, 0.4f, PK_SPARK);
        GridForce(end, 14, 160);
        o = Vector2Add(end, Vector2Scale(nrm, 0.5f));
        d = Vector2Subtract(d, Vector2Scale(nrm, 2 * Vector2DotProduct(d, nrm)));
    }
    AddBeam(pts, n, p->col, 9);
    for (int i = 0; i < n - 1; i++) {
        Vector2 a = pts[i], b = pts[i + 1];
        float len = Vector2Distance(a, b);
        for (float s = 0; s < len; s += 40) {
            Vector2 q = Vector2Lerp(a, b, s / len);
            Emit(PK_DOT, q, VAng(frange(0, 2 * PI), frange(10, 80)), frange(0.2f, 0.5f), frange(10, 22), p->col, 2);
        }
    }
}

static void Fire(Player *p) {
    Vector2 d = p->aimDir;
    Vector2 muz = Vector2Add(p->pos, Vector2Scale(d, 26));
    float ang = atan2f(d.y, d.x);
    p->shots++;
    switch (p->weapon) {
        case W_BLASTER:
            EmitShot(p, muz, Vector2Add(Vector2Scale(d, 1150), Vector2Scale(p->vel, 0.2f)), 1.3f, 7, 1.0f, BK_NORMAL, 1);
            p->fireCD = 0.14f;
            PlaySfx(p->idx == 0 ? SFX_SHOOT : SFX_SHOOT2, 0.32f, frange(0.95f, 1.05f));
            break;
        case W_SPREAD:
            for (int i = -2; i <= 2; i++)
                EmitShot(p, muz, VAng(ang + i * 0.16f, 1000), 0.65f, 7, 0.8f, BK_NORMAL, 0);
            p->fireCD = 0.3f; PlaySfx(SFX_SPREAD, 0.45f, frange(0.95f, 1.05f));
            break;
        case W_RAPID:
            EmitShot(p, muz, VAng(ang + frange(-0.07f, 0.07f), 1350), 1.0f, 6, 0.5f, BK_NORMAL, 0);
            p->fireCD = 0.065f; PlaySfx(SFX_RAPID, 0.25f, frange(0.9f, 1.1f));
            break;
        case W_RAIL:
            FireRail(p, muz, d);
            p->fireCD = 0.8f; p->vel = Vector2Subtract(p->vel, Vector2Scale(d, 380));
            Kick(0.28f, 0, 0.006f); PlaySfx(SFX_RAIL, 0.55f, frange(0.95f, 1.05f));
            Rumble(p->dev, 0.6f, 0.4f, 150);
            break;
        case W_HOMING:
            EmitShot(p, muz, VAng(ang - 0.55f, 560), 2.4f, 8, 1.2f, BK_MISSILE, 0);
            EmitShot(p, muz, VAng(ang + 0.55f, 560), 2.4f, 8, 1.2f, BK_MISSILE, 0);
            p->fireCD = 0.34f; PlaySfx(SFX_MISSILE, 0.4f, frange(0.9f, 1.1f));
            break;
    }
    Emit(PK_DOT, muz, Vector2Scale(p->vel, 0.5f), 0.08f, 46, p->col, 0);
    for (int i = 0; i < 3; i++) Emit(PK_SPARK, muz, VAng(ang + frange(-0.4f, 0.4f), frange(200, 500)), 0.15f, 2, p->col, 6);
    p->vel = Vector2Subtract(p->vel, Vector2Scale(d, 30));
}

static void KillPlayer(Player *v, int attacker) {
    if (!v->alive) return;
    v->alive = false; v->deaths++;
    Explosion(v->pos, v->col, 1.6f);
    Explosion(v->pos, WHITE, 0.6f);
    AddRing(v->pos, 420, 0.9f, 14, v->col);
    AddRing(v->pos, 250, 0.6f, 8, WHITE);
    AddShock(v->pos, 1.0f, 0.9f);
    GridForce(v->pos, 42, 460);
    gridHeatCol = v->col;
    Kick(0.75f, 0.1f, 0.02f);
    Flash(v->col, 0.35f);
    PlaySfx(SFX_BIGBOOM, 0.9f, 1.0f);
    Rumble(v->dev, 1, 1, 500);
    if (W.mode == MODE_VS) {
        Player *o = &W.pl[1 - v->idx];
        Rumble(o->dev, 0.5f, 0.3f, 250);
        if (W.phase == PH_FIGHT) {
            o->roundWins++; o->kills++;
            W.lastWinner = o->idx;
            W.phase = PH_ROUNDEND; W.phaseT = 0;
            SlowMo(0.22f, 1.3f);
            W.camFocus = v->pos; W.camFocusW = 1; W.camZoom = 1.22f;
        }
    } else {
        W.mult = 1; W.multKills = 0;
        if (W.lives > 0) { W.lives--; v->respawnT = 2.2f; }
        else v->respawnT = -1;
        // clear nearby enemies so the player doesn't instantly die on respawn
        for (int i = 0; i < MAX_ENEMIES; i++) {
            Enemy *e = &W.en[i];
            if (e->active && Vector2Distance(e->pos, v->pos) < 260 && e->type != E_WELL) { Explosion(e->pos, E_COL[e->type], 0.5f); e->active = false; }
        }
        SlowMo(0.3f, 0.8f);
    }
    (void)attacker;
}

static void HurtPlayer(Player *v, float dmg, Vector2 dir, int attacker) {
    if (!v->alive || v->invuln > 0 || v->dashT > 0 || v->spawnT > 0) return;
    if (W.phase != PH_FIGHT) return;
    if (v->shieldT > 0) {
        v->shieldT = 0; v->invuln = 0.6f;
        PlaySfx(SFX_SHIELD, 0.6f, 1); AddRing(v->pos, 160, 0.5f, 8, PU_COL[PU_SHIELD]);
        Burst(v->pos, 40, 200, 700, PU_COL[PU_SHIELD], 0.6f, PK_SPARK);
        Kick(0.2f, 0.03f, 0.004f); Rumble(v->dev, 0.4f, 0.6f, 150);
        return;
    }
    if (attacker >= 0 && attacker < 2) { W.pl[attacker].hits++; W.pl[attacker].dmgDealt += dmg; }
    if (W.mode == MODE_COOP) {
        v->hp -= 1; v->hitFlash = 1; v->invuln = 1.2f; v->healT = 0;
        v->vel = Vector2Add(v->vel, Vector2Scale(dir, 320));
        Burst(v->pos, 26, 150, 650, v->col, 0.5f, PK_SPARK);
        Burst(v->pos, 10, 100, 400, WHITE, 0.3f, PK_SPARK);
        GridForce(v->pos, 16, 200);
        Kick(0.3f, 0.05f, 0.008f);
        Flash(C_RED, 0.12f);
        PlaySfx(SFX_HIT, 0.7f, 0.9f);
        Rumble(v->dev, 0.8f, 0.6f, 180);
        if (W.mult > 1) { W.mult--; W.multKills = 0; }
        if (v->hp <= 0) { v->hp = 0; DownPlayer(v); }
        return;
    }
    v->hp -= dmg; v->hitFlash = 1;
    v->vel = Vector2Add(v->vel, Vector2Scale(dir, 280));
    Burst(v->pos, 24, 150, 650, v->col, 0.5f, PK_SPARK);
    Burst(v->pos, 8, 100, 400, WHITE, 0.3f, PK_SPARK);
    GridForce(v->pos, 14, 180);
    Kick(0.2f + dmg * 0.05f, 0.035f + dmg * 0.01f, 0.006f);
    PlaySfx(SFX_HIT, 0.6f, frange(0.9f, 1.1f));
    Rumble(v->dev, 0.7f, 0.5f, 140);
    if (v->hp <= 0) { v->hp = 0; KillPlayer(v, attacker); }
}

static void ApplyPowerUp(Player *p, int type);

static void PlayerUpdate(Player *p, float dt) {
    if (!p->active) return;
    if (!p->alive) {
        if (W.mode == MODE_COOP && p->downed) { DownedUpdate(p, dt); return; }
        if (W.mode == MODE_COOP && p->respawnT > 0) {
            p->respawnT -= dt;
            if (p->respawnT <= 0) {
                Vector2 sp = V2(ACX + (p->idx == 0 ? -120 : 120), ACY);
                for (int i = 0; i < MAX_ENEMIES; i++)
                    if (W.en[i].active && Vector2Distance(W.en[i].pos, sp) < CD()->clearR + 40 && W.en[i].type != E_WELL && !IsBig(W.en[i].type)) { Explosion(W.en[i].pos, E_COL[W.en[i].type], 0.5f); W.en[i].active = false; }
                if (PointBlocked(sp, PLAYER_R + 4)) sp = RandomFreeSpot(60, 0);
                SpawnPlayer(p, sp, -PI / 2);
                PlaySfx(SFX_SPAWN, 0.6f, 0.8f);
            }
        }
        return;
    }
    PadRaw *in = &p->in, *pv = &p->inPrev;
    p->invuln -= dt; p->dashCD -= dt; p->fireCD -= dt; p->spawnT -= dt; if (p->spawnT < 0) p->spawnT = 0;
    p->hitFlash = Approach(p->hitFlash, 0, dt * 5);
    p->dispHp = Approach(p->dispHp, p->hp, dt * 6);
    if (p->shieldT > 0) p->shieldT -= dt;
    if (p->weapon != W_BLASTER) { p->weaponT -= dt; if (p->weaponT <= 0) { p->weapon = W_BLASTER; AddText(V2(p->pos.x, p->pos.y - 50), "BLASTER", C_DIM, 34, 1.0f); } }

    bool fireBtn = in->btn[BTN_RT] || in->btn[BTN_RB] || in->btn[BTN_X];
    bool firing = false;
    if (in->aimMag > 0.3f) {
        p->aimDir = in->aim;
        firing = in->aimMag > 0.5f;
    } else if (Vector2Length(in->move) > 0.25f && !fireBtn) {
        float want = atan2f(in->move.y, in->move.x), cur = atan2f(p->aimDir.y, p->aimDir.x);
        cur += AngDiff(cur, want) * (1 - expf(-10 * dt));
        p->aimDir = VAng(cur, 1);
    }
    if (fireBtn) firing = true;
    float targetAng = atan2f(p->aimDir.y, p->aimDir.x);
    p->angle += AngDiff(p->angle, targetAng) * (1 - expf(-30 * dt));

    bool dashPress = (in->btn[BTN_A] && !pv->btn[BTN_A]) || (in->btn[BTN_LB] && !pv->btn[BTN_LB]) || (in->btn[BTN_LT] && !pv->btn[BTN_LT]);
    if (dashPress && p->dashCD <= 0 && W.phase != PH_ROUNDEND) {
        Vector2 dd = Vector2Length(in->move) > 0.2f ? Vector2Normalize(in->move) : p->aimDir;
        p->dashDir = dd; p->dashT = 0.16f; p->dashCD = 0.85f; p->vel = Vector2Scale(dd, 1650);
        p->dashes++;
        PlaySfx(SFX_DASH, 0.5f, frange(0.95f, 1.1f));
        AddRing(p->pos, 70, 0.3f, 5, p->col);
        GridForce(p->pos, 8, 140);
        Rumble(p->dev, 0.2f, 0.25f, 80);
    }
    if (p->dashT > 0) {
        p->dashT -= dt;
        Emit(PK_DOT, p->pos, V2(0, 0), 0.35f, 46, ColA(p->col, 0.7f), 0);
    } else {
        Vector2 target = Vector2Scale(in->move, 560);
        float k = 1 - expf(-13 * dt);
        p->vel = Vector2Add(p->vel, Vector2Scale(Vector2Subtract(target, p->vel), k));
    }
    // gravity well
    if (W.hasWell) {
        Vector2 to = Vector2Subtract(WellPos(), p->pos);
        float d = Vector2Length(to);
        float acc = 1.6e7f / (d * d + 60000);
        p->vel = Vector2Add(p->vel, Vector2Scale(to, acc * dt / (d + 1)));
        if (d < 50 + PLAYER_R) {
            p->vel = Vector2Scale(Vector2Normalize(Vector2Negate(to)), 900);
            HurtPlayer(p, 1.5f, Vector2Normalize(Vector2Negate(to)), -1);
        }
    }
    // coop: wells pull players too
    if (W.mode == MODE_COOP) {
        for (int i = 0; i < MAX_ENEMIES; i++) {
            Enemy *e = &W.en[i];
            if (!e->active || e->type != E_WELL || e->spawnT > 0) continue;
            Vector2 to = Vector2Subtract(e->pos, p->pos); float d = Vector2Length(to);
            float acc = 9e6f / (d * d + 50000);
            p->vel = Vector2Add(p->vel, Vector2Scale(to, acc * dt / (d + 1)));
        }
    }
    p->pos = Vector2Add(p->pos, Vector2Scale(p->vel, dt));
    if (CollideWorld(&p->pos, &p->vel, PLAYER_R, 0.3f) && p->dashT > 0) GridForce(p->pos, 6, 100);

    // storm zone
    if ((W.mode == MODE_VS || W.mode == MODE_COOP) && W.stormInset > 0) {
        float ix = W.stormInset, iy = W.stormInset * 0.55f;
        Rectangle in2 = { AL + ix, AT + iy, (AR - AL) - 2 * ix, (AB - AT) - 2 * iy };
        if (!CheckCollisionPointRec(p->pos, in2)) {
            Vector2 c = V2(ACX, ACY), to = Vector2Normalize(Vector2Subtract(c, p->pos));
            p->vel = Vector2Add(p->vel, Vector2Scale(to, 1400 * dt));
            p->stormTick -= dt;
            if (p->stormTick <= 0 && W.phase == PH_FIGHT && W.mode == MODE_COOP) {
                p->stormTick = 1.3f;
                HurtPlayer(p, 1, to, -1);
                if (!p->alive) return;
            } else if (p->stormTick <= 0 && W.phase == PH_FIGHT) {
                p->stormTick = 0.45f;
                p->hp -= 0.6f; p->hitFlash = 1;
                Burst(p->pos, 10, 100, 400, C_RED, 0.4f, PK_SPARK);
                PlaySfx(SFX_HIT, 0.35f, 1.4f); Rumble(p->dev, 0.3f, 0.2f, 80);
                if (p->hp <= 0) { p->hp = 0; KillPlayer(p, 1 - p->idx); return; }
            }
        }
    }

    bool canFire = (W.phase == PH_FIGHT) || (W.mode == MODE_COOP && W.phase != PH_GAMEOVER);
    if (firing && p->fireCD <= 0 && canFire && p->spawnT <= 0) Fire(p);

    // engine particles
    float sp = Vector2Length(p->vel);
    p->thrust += dt;
    if (sp > 80 && p->thrust > 0.016f) {
        p->thrust = 0;
        Vector2 back = Vector2Subtract(p->pos, Vector2Scale(Vector2Normalize(p->vel), 18));
        Emit(PK_DOT, back, Vector2Add(Vector2Scale(p->vel, -0.3f), VAng(frange(0, 6.28f), 40)), 0.35f, frange(14, 22), p->col, 3);
    }
    // trail
    p->trailTimer += dt;
    if (p->trailTimer > 0.016f) {
        p->trailTimer = 0;
        p->trailHead = (p->trailHead + 1) % TRAIL_LEN;
        p->trail[p->trailHead] = p->pos;
    }
}

//------------------------------------------------------------------ power-ups
static void SpawnPowerUp(void) {
    int n = 0; for (int i = 0; i < MAX_POWERUPS; i++) if (W.pu[i].active && W.pu[i].type != PU_REPAIR) n++;
    if (n >= (W.mode == MODE_COOP ? 3 : 2)) return;
    for (int i = 0; i < MAX_POWERUPS; i++) if (!W.pu[i].active) {
        PowerUp *u = &W.pu[i];
        u->active = true; u->pos = RandomFreeSpot(80, 200); u->life = 12; u->t = 0;
        if (PointBlocked(u->pos, 40)) { u->active = false; return; }
        if (W.mode == MODE_COOP) {
            float r = frand();
            u->type = r < 0.08f ? PU_NOVA : (r < 0.24f ? PU_SHIELD : rand() % 4);
        } else u->type = rand() % 5;
        AddRing(u->pos, 120, 0.5f, 5, PU_COL[u->type]);
        PlaySfx(SFX_SPAWN, 0.35f, 1.4f);
        return;
    }
}

static void NovaBomb(Player *p) {
    PlaySfx(SFX_NOVA, 1.0f, 1.0f);
    Flash(WHITE, 0.6f);
    AddShock(p->pos, 1.4f, 1.3f);
    AddRing(p->pos, 1500, 1.4f, 30, WHITE);
    AddRing(p->pos, 1000, 1.0f, 18, p->col);
    GridForce(p->pos, 70, 1400);
    Kick(0.9f, 0.08f, 0.03f);
    for (int i = 0; i < MAX_ENEMIES; i++) if (W.en[i].active && W.en[i].spawnT <= 0) {
        Enemy *e = &W.en[i];
        if (IsBoss(e->type) || IsMiniBoss(e->type)) { e->hp -= e->maxHp * 0.25f; e->hitFlash = 1; if (e->hp <= 0) KillEnemy(e, p->idx); }
        else KillEnemy(e, p->idx);
    }
    for (int i = 0; i < MAX_BULLETS; i++) if (W.bullets[i].active && W.bullets[i].kind == BK_ENEMY) W.bullets[i].active = false;
    Rumble(p->dev, 1, 1, 600);
}

static void ApplyPowerUp(Player *p, int type) {
    p->pickups++;
    switch (type) {
        case PU_SPREAD: p->weapon = W_SPREAD; p->weaponT = 12; break;
        case PU_RAPID: p->weapon = W_RAPID; p->weaponT = 12; break;
        case PU_RAIL: p->weapon = W_RAIL; p->weaponT = 12; break;
        case PU_HOMING: p->weapon = W_HOMING; p->weaponT = 12; break;
        case PU_SHIELD: p->shieldT = 12; break;
        case PU_NOVA: NovaBomb(p); break;
        case PU_REPAIR:
            if (p->hp < p->maxHp) { p->hp = fminf(p->maxHp, p->hp + 2); PlaySfx(SFX_HEAL, 0.6f, 1); Burst(p->pos, 24, 80, 300, C_GREEN, 0.6f, PK_DOT); }
            else { W.score += 500L * W.mult; CreditScore(p->idx, 500L * W.mult); AddText(V2(p->pos.x, p->pos.y - 70), "+500", C_GREEN, 34, 1.0f); }
            break;
    }
}

static void PowerUpsUpdate(float dt) {
    if (W.phase == PH_FIGHT) {
        W.puTimer -= dt;
        if (W.puTimer <= 0) { SpawnPowerUp(); W.puTimer = frange(7, 11); }
    }
    for (int i = 0; i < MAX_POWERUPS; i++) {
        PowerUp *u = &W.pu[i];
        if (!u->active) continue;
        u->t += dt; u->life -= dt;
        if (u->life <= 0) { u->active = false; Burst(u->pos, 12, 50, 200, PU_COL[u->type], 0.4f, PK_DOT); continue; }
        for (int k = 0; k < 2; k++) {
            Player *p = &W.pl[k];
            if (!p->active || !p->alive) continue;
            if (Vector2Distance(p->pos, u->pos) < 46) {
                u->active = false;
                ApplyPowerUp(p, u->type);
                PlaySfx(SFX_POWERUP, 0.55f, 1);
                AddText(V2(u->pos.x, u->pos.y - 40), PU_NAMES[u->type], PU_COL[u->type], 40, 1.4f);
                AddRing(u->pos, 160, 0.5f, 7, PU_COL[u->type]);
                Burst(u->pos, 30, 100, 500, PU_COL[u->type], 0.6f, PK_SPARK);
                GridForce(u->pos, 12, 200);
                Rumble(p->dev, 0.2f, 0.5f, 120);
                break;
            }
        }
    }
}

//------------------------------------------------------------------ enemies (co-op)
static int CountEnemies(void) { int n = 0; for (int i = 0; i < MAX_ENEMIES; i++) if (W.en[i].active) n++; return n; }

static Enemy *SpawnEnemy(int type, Vector2 pos, float spawnDelay) {
    for (int i = 0; i < MAX_ENEMIES; i++) if (!W.en[i].active) {
        Enemy *e = &W.en[i];
        memset(e, 0, sizeof(*e));
        e->active = true; e->type = type; e->pos = pos; e->radius = E_R[type];
        float hpScale = 1.0f + (W.wave > 8 ? (W.wave - 8) * 0.08f : 0);
        const CoopTune *cd = CD();
        float hp = E_HP[type] * (type == E_WELL ? hpScale : 1.0f);
        float solo = W.pl[1].active ? 1.0f : 0.7f;
        if (IsBoss(type) || type == E_POD) hp *= cd->hp * (1 + 0.45f * fmaxf(0, BossNumber(W.wave) - 1)) * solo;
        else if (IsMiniBoss(type)) hp *= cd->hp * (1 + 0.07f * W.wave) * solo;
        else if (type != E_MINI) hp *= cd->hp * (1 + cd->hpWave * fmaxf(0, W.wave - 3));
        e->score = (int)(E_SCORE[type] * cd->pts);
        e->link = -1;
        if (W.wave >= cd->eliteFrom && type != E_MINI && type != E_WELL && !IsBig(type) && frand() < cd->elite) {
            e->elite = true; hp *= 2.5f; e->score *= 3; e->radius *= 1.18f;
        }
        e->hp = e->maxHp = hp;
        e->spawnT = spawnDelay; e->angle = frange(0, 2 * PI);
        e->vel = VAng(frange(0, 2 * PI), type == E_DRIFTER ? 130 : 40);
        e->fireCD = frange(1.0f, 2.5f);
        return e;
    }
    return NULL;
}

static Player *NearestPlayer(Vector2 p, float *outD) {
    Player *best = NULL; float bd = 1e9f;
    for (int k = 0; k < 2; k++) {
        Player *q = &W.pl[k];
        if (!q->active || !q->alive) continue;
        float d = Vector2Distance(q->pos, p);
        if (d < bd) { bd = d; best = q; }
    }
    if (outD) *outD = bd;
    return best;
}

// credit points to a player (-2 = split between both, -1 = nobody)
static void CreditScore(int k, long pts) {
    if (k == -2) {
        if (W.pl[1].active) { W.pl[0].score += pts / 2; W.pl[1].score += pts - pts / 2; }
        else W.pl[0].score += pts;
    } else if (k >= 0 && k < 2) W.pl[k].score += pts;
}

static void KillEnemy(Enemy *e, int killer) {
    if (!e->active) return;
    e->active = false;
    long pts = (long)e->score * W.mult;
    W.score += pts; W.waveKills++;
    CreditScore(killer, pts);
    if (killer >= 0 && killer < 2) W.pl[killer].kills++;
    float sc = e->radius / 22.0f;
    Explosion(e->pos, E_COL[e->type], 0.55f * sc + 0.2f);
    GridForce(e->pos, 14 * sc, 140 + 60 * sc);
    PlaySfx(SFX_EXPLODE, 0.35f + 0.15f * sc, frange(1.25f, 1.55f) / sqrtf(sc));
    Kick(0.06f * sc, 0, 0.002f);
    if (e->type == E_SPLITTER) {
        for (int i = 0; i < 3; i++) {
            Enemy *m = SpawnEnemy(E_MINI, Vector2Add(e->pos, VAng(i * 2.094f, 14)), 0);
            if (m) m->vel = VAng(i * 2.094f + frange(-0.3f, 0.3f), 380);
        }
    }
    if (IsBoss(e->type)) {
        AddShock(e->pos, 1.6f, 1.6f);
        AddRing(e->pos, 1400, 1.5f, 30, WHITE);
        AddRing(e->pos, 900, 1.1f, 20, E_COL[e->type]);
        for (int k = 0; k < 6; k++) Explosion(Vector2Add(e->pos, VAng(k * 1.047f, 70)), E_COL[e->type], 0.9f);
        Flash(WHITE, 0.7f); GridForce(e->pos, 90, 1200);
        Kick(1.2f, 0.15f, 0.04f); SlowMo(0.25f, 1.4f);
        PlaySfx(SFX_BIGBOOM, 1.0f, 0.8f); PlaySfx(SFX_FANFARE, 0.8f, 1);
        AddText(V2(ACX, ACY - 160), TextFormat("%s DESTROYED", BigName(e->type)), C_GOLD, 72, 2.4f);
        AddText(V2(ACX, ACY - 90), "EXTRA SHIP", C_GREEN, 50, 2.4f);
        W.lives++; PlaySfx(SFX_LIFE, 0.7f, 1);
        for (int i = 0; i < MAX_BULLETS; i++) if (W.bullets[i].active && W.bullets[i].kind == BK_ENEMY) W.bullets[i].active = false;
        for (int k = 0; k < 2; k++) Rumble(W.pl[k].dev, 1, 1, 700);
    }
    if (IsMiniBoss(e->type)) {
        AddShock(e->pos, 0.9f, 0.9f);
        AddRing(e->pos, 600, 1.0f, 16, E_COL[e->type]);
        for (int k = 0; k < 3; k++) Explosion(Vector2Add(e->pos, VAng(k * 2.09f, 40)), E_COL[e->type], 0.7f);
        Flash(E_COL[e->type], 0.3f); GridForce(e->pos, 50, 600);
        Kick(0.7f, 0.08f, 0.02f);
        PlaySfx(SFX_BIGBOOM, 0.8f, 1.0f);
        AddText(V2(e->pos.x, e->pos.y - 60), TextFormat("%s DOWN", BigName(e->type)), E_COL[e->type], 48, 1.6f);
    }
    if (e->type == E_WELL) {
        AddShock(e->pos, 1.1f, 1.0f);
        AddRing(e->pos, 500, 0.9f, 16, E_COL[E_WELL]);
        Flash(E_COL[E_WELL], 0.3f);
        GridForce(e->pos, 50, 500);
        Kick(0.6f, 0.08f, 0.02f);
        PlaySfx(SFX_BIGBOOM, 0.8f, 1.1f);
    }
    if (pts >= 500 || W.mult > 1) {
        char buf[32]; snprintf(buf, sizeof(buf), "%ld", pts);
        AddText(e->pos, buf, ColLerp(E_COL[e->type], WHITE, 0.5f), 30 + (pts >= 1000 ? 12 : 0), 0.8f);
    }
    // multiplier
    W.multKills++;
    if (W.mult < 10 && W.multKills >= 8 + W.mult * 4) {
        W.mult++; W.multKills = 0;
        char buf[32]; snprintf(buf, sizeof(buf), "x%d MULTIPLIER", W.mult);
        AddText(V2(ACX, AT + 70), buf, C_GOLD, 46, 1.4f);
        PlaySfx(SFX_POWERUP, 0.4f, 1.5f);
    }
    {
        bool hurt = false;
        for (int k = 0; k < 2; k++) if (W.pl[k].active && (W.pl[k].hp < W.pl[k].maxHp || W.pl[k].downed)) hurt = true;
        float ch = CD()->repair * (hurt ? 2.0f : 1.0f);
        if (IsMiniBoss(e->type)) {
            for (int i = 0; i < MAX_POWERUPS; i++) if (!W.pu[i].active) { W.pu[i] = (PowerUp){ true, e->pos, PU_REPAIR, 12, 0 }; break; }
        } else if (IsBoss(e->type)) {
            for (int r = 0; r < 3; r++) for (int i = 0; i < MAX_POWERUPS; i++) if (!W.pu[i].active) {
                W.pu[i] = (PowerUp){ true, Vector2Add(e->pos, VAng(r * 2.094f, 90)), PU_REPAIR, 14, 0 };
                break;
            }
        } else if (frand() < ch && !PointBlocked(e->pos, 30)) {
            for (int i = 0; i < MAX_POWERUPS; i++) if (!W.pu[i].active) {
                W.pu[i] = (PowerUp){ true, e->pos, PU_REPAIR, 9, 0 };
                break;
            }
        }
    }
    if (W.score >= W.nextLife) {
        W.lives++; W.nextLife += 100000;
        AddText(V2(ACX, ACY - 120), "EXTRA SHIP", C_GREEN, 60, 2.0f);
        PlaySfx(SFX_LIFE, 0.7f, 1);
    }
}

static void EnemyFire(Vector2 pos, Vector2 d, float sp, float rad, Color col) {
    for (int i = 0; i < MAX_BULLETS; i++) if (!W.bullets[i].active) {
        Bullet *b = &W.bullets[i];
        b->active = true; b->pos = pos; b->vel = Vector2Scale(d, sp);
        b->life = 4.0f; b->radius = rad; b->dmg = 1; b->owner = 2; b->kind = BK_ENEMY; b->bounces = 0; b->age = 0;
        b->col = col;
        return;
    }
}

static void EnemyShoot(Enemy *e, Player *t) {
    Vector2 d = Vector2Normalize(Vector2Subtract(t->pos, e->pos));
    float sp = fminf(360 + W.wave * 8, 520) * CD()->speed;
    for (int i = 0; i < MAX_BULLETS; i++) if (!W.bullets[i].active) {
        Bullet *b = &W.bullets[i];
        b->active = true; b->pos = Vector2Add(e->pos, Vector2Scale(d, e->radius + 6)); b->vel = Vector2Scale(d, sp);
        b->life = 3.5f; b->radius = 9; b->dmg = 1; b->owner = 2; b->kind = BK_ENEMY; b->bounces = 0; b->age = 0;
        b->col = (Color){ 255, 110, 40, 255 };
        break;
    }
    PlaySfx(SFX_ENEMYSHOT, 0.3f, frange(0.9f, 1.1f));
    Emit(PK_DOT, e->pos, V2(0, 0), 0.12f, 50, E_COL[E_GUNNER], 0);
}


// OVERMIND: the boss every 10th wave. A shield ring with three gaps turns slowly round it.
static bool BossShieldBlocks(Enemy *e, Vector2 p) {
    float a = atan2f(p.y - e->pos.y, p.x - e->pos.x) - e->shield;
    float seg = 2 * PI / 3;
    a = fmodf(a, seg); if (a < 0) a += seg;
    return a < seg * 0.68f;
}

static void BossUpdate(Enemy *e, Player *tg, Vector2 toT, float td, float dt) {
    float rage = e->hp < e->maxHp * 0.4f ? 1.35f : 1.0f;     // faster once badly hurt
    float dk = CD()->speed;
    e->shield += dt * 0.7f * rage;
    e->angle += dt * 0.5f;
    e->stateT -= dt * rage;
    if (e->state != 3) {   // drift towards the players, but keep some room
        Vector2 want = tg ? Vector2Add(tg->pos, Vector2Scale(toT, -380)) : V2(ACX, ACY);
        Vector2 d = Vector2Subtract(want, e->pos);
        e->vel = Vector2Add(e->vel, Vector2Scale(Vector2Normalize(d), 120 * dt));
        float sp = Vector2Length(e->vel), mx = 80 * dk * rage; if (sp > mx) e->vel = Vector2Scale(e->vel, mx / sp);
    }
    if (W.phase != PH_FIGHT) return;
    Color bc = E_COL[E_BOSS];
    switch (e->state) {
        case 0:   // radial burst, two staggered rings
            if (e->stateT <= 0) {
                int n = 18 + 2 * S.coopDiff;
                for (int ring = 0; ring < 2; ring++)
                    for (int k = 0; k < n; k++) {
                        Vector2 d = VAng(e->shield + (k + ring * 0.5f) * 2 * PI / n, 1);
                        EnemyFire(Vector2Add(e->pos, Vector2Scale(d, e->radius + 30)), d, (300 + ring * 90) * dk, 11, (Color){ 255, 60, 90, 255 });
                    }
                PlaySfx(SFX_BIGBOOM, 0.5f, 1.6f); AddRing(e->pos, 300, 0.5f, 10, bc); GridForce(e->pos, 25, 400);
                e->state = 1; e->stateT = 2.6f;
            }
            break;
        case 1:   // calls in minis
            if (e->stateT <= 0) {
                int n = 4 + S.coopDiff * 2;
                for (int k = 0; k < n; k++) {
                    Enemy *m = SpawnEnemy(k % 3 == 2 ? E_SEEKER : E_MINI, Vector2Add(e->pos, VAng(k * 2 * PI / n, e->radius + 40)), 0.3f);
                    if (m) m->vel = VAng(k * 2 * PI / n, 300);
                }
                PlaySfx(SFX_SPAWN, 0.7f, 0.6f); AddRing(e->pos, 220, 0.4f, 8, E_COL[E_MINI]);
                e->state = 2; e->stateT = 2.2f; W.bossVolley = 0;
            }
            break;
        case 2:   // aimed fan volleys
            if (e->stateT <= 0 && tg) {
                int spread = 5;
                float base = atan2f(toT.y, toT.x);
                for (int k = 0; k < spread; k++) {
                    Vector2 d = VAng(base + (k - spread / 2) * 0.13f, 1);
                    EnemyFire(Vector2Add(e->pos, Vector2Scale(d, e->radius + 30)), d, 560 * dk, 10, (Color){ 255, 140, 40, 255 });
                }
                PlaySfx(SFX_ENEMYSHOT, 0.6f, 0.7f);
                W.bossVolley++;
                e->stateT = 0.35f;
                if (W.bossVolley >= 3 + S.coopDiff) { e->state = 3; e->stateT = 0.9f; e->aimDir = toT; PlaySfx(SFX_RUMBLE, 0.8f, 0.8f); }
            }
            break;
        case 3:   // wind up, then charge
            if (e->stateT > 0) {
                e->vel = Vector2Scale(e->vel, 1 - 5 * dt);
                if (e->stateT > 0.3f && tg) e->aimDir = toT;
                if (e->stateT - dt * rage <= 0) { e->vel = Vector2Scale(e->aimDir, 720 * dk); PlaySfx(SFX_DASH, 0.8f, 0.5f); Kick(0.4f, 0.05f, 0.01f); }
            } else {
                GridForce(e->pos, 6, 220);
                if (e->stateT < -0.75f) { e->state = 0; e->stateT = 1.4f; }
            }
            break;
    }
    (void)td;
}


// ------------------------------------------------------------------ bosses and mini bosses
static void AnnounceBig(int type, bool boss) {
    AddText(V2(ACX, ACY - 200), boss ? TextFormat("BOSS: %s", BigName(type)) : TextFormat("MINI BOSS: %s", BigName(type)), E_COL[type], boss ? 64 : 52, 2.2f);
    PlaySfx(SFX_RUMBLE, boss ? 1.0f : 0.7f, boss ? 0.5f : 0.8f); PlaySfx(SFX_WAVE, 0.7f, boss ? 0.6f : 0.85f);
    Flash(E_COL[type], boss ? 0.4f : 0.25f); Kick(boss ? 0.8f : 0.5f, 0.1f, 0.02f);
}

static Vector2 BigSpawnSpot(void) {
    // the free spot furthest from both players
    Vector2 best = V2(ACX, AT + 200); float bd = -1;
    for (int k = 0; k < 12; k++) {
        Vector2 c = RandomFreeSpot(120, 0); float d = 1e9f;
        for (int p = 0; p < 2; p++) if (W.pl[p].active && W.pl[p].alive) d = fminf(d, Vector2Distance(c, W.pl[p].pos));
        if (d > bd) { bd = d; best = c; }
    }
    return best;
}

static void SpawnHydraPods(Enemy *h, int n) {
    int hi = (int)(h - W.en);
    for (int k = 0; k < n; k++) {
        Enemy *p = SpawnEnemy(E_POD, h->pos, 0.6f);
        if (p) { p->link = hi; p->aux = k * 2 * PI / n; p->fireCD = 1.5f + k * 0.4f; }
    }
}

static void SpawnBoss(int type) {
    Enemy *b = SpawnEnemy(type, V2(ACX, AT + 220), 2.0f);
    if (!b) return;
    b->stateT = 3.0f; b->vel = V2(0, 0);
    if (type == E_HYDRA) { b->aux = 4 + (S.coopDiff >= 2 ? 1 : 0) + (BossNumber(W.wave) >= 4 ? 1 : 0); SpawnHydraPods(b, (int)b->aux); }
    AnnounceBig(type, true);
}

static void SpawnMiniBoss(int type) {
    Vector2 at = BigSpawnSpot();
    if (type == E_TWIN) {
        Enemy *a = SpawnEnemy(E_TWIN, Vector2Add(at, V2(-140, 0)), 1.2f);
        Enemy *b = SpawnEnemy(E_TWIN, Vector2Add(at, V2(140, 0)), 1.2f);
        if (a && b) { a->link = (int)(b - W.en); b->link = (int)(a - W.en); a->shield = 0; b->shield = PI; a->aux = b->aux = 0; }
    } else {
        Enemy *e = SpawnEnemy(type, at, 1.2f);
        if (e) e->stateT = 2.0f;
    }
    AnnounceBig(type, false);
}

static float SegDist(Vector2 p, Vector2 a, Vector2 b) {
    Vector2 ab = Vector2Subtract(b, a);
    float t = Clamp(Vector2DotProduct(Vector2Subtract(p, a), ab) / fmaxf(1, Vector2DotProduct(ab, ab)), 0, 1);
    return Vector2Distance(p, Vector2Add(a, Vector2Scale(ab, t)));
}

static void BeamHurt(Vector2 a, Vector2 b, float w) {
    for (int k = 0; k < 2; k++) {
        Player *p = &W.pl[k];
        if (!p->active || !p->alive) continue;
        if (SegDist(p->pos, a, b) < PLAYER_R + w) HurtPlayer(p, 1, Vector2Normalize(VPerp(Vector2Subtract(b, a))), -1);
    }
}

static void SteerTo(Enemy *e, Vector2 want, float acc, float maxSp, float dt) {
    Vector2 d = Vector2Subtract(want, e->pos);
    float L = Vector2Length(d);
    if (L > 1) e->vel = Vector2Add(e->vel, Vector2Scale(d, acc * dt / L));
    float sp = Vector2Length(e->vel); if (sp > maxSp) e->vel = Vector2Scale(e->vel, maxSp / sp);
}

// how many beams the warden sweeps with, and where they point
static int WardenBeams(void) { return 2 + (S.coopDiff >= 2 ? 1 : 0) + (BossNumber(W.wave) >= 5 ? 1 : 0); }
static Vector2 WardenBeamEnd(Enemy *e, int k) {
    Vector2 d = VAng(e->shield + k * 2 * PI / WardenBeams(), 1), nrm;
    return Vector2Add(e->pos, Vector2Scale(d, Raycast(e->pos, d, &nrm)));
}

// WARDEN: sweeping laser beams, aimed bursts, and phasing across the arena
static void WardenUpdate(Enemy *e, Player *tg, Vector2 toT, float dt) {
    float dk = CD()->speed, rage = e->hp < e->maxHp * 0.4f ? 1.3f : 1.0f;
    e->angle += dt * 0.4f;
    e->stateT -= dt * rage;
    if (W.phase != PH_FIGHT) { e->vel = Vector2Scale(e->vel, 1 - 3 * dt); return; }
    switch (e->state) {
        case 0:   // telegraph beams (aux 0) then sweep (aux 1)
            e->vel = Vector2Scale(e->vel, 1 - 4 * dt);
            if (e->aux == 0) {
                if (e->stateT <= 0) { e->aux = 1; e->stateT = 3.6f; PlaySfx(SFX_LASER, 0.8f, 0.6f); Kick(0.3f, 0.03f, 0.01f); }
            } else {
                e->shield += dt * 0.65f * dk * rage * (e->fireCD > 0 ? 1 : -1);
                for (int k = 0; k < WardenBeams(); k++) {
                    Vector2 end = WardenBeamEnd(e, k);
                    BeamHurt(e->pos, end, 12);
                    if (frand() < 0.5f) Emit(PK_SPARK, end, VAng(frange(0, 6.28f), frange(100, 400)), 0.3f, 3, E_COL[E_WARDEN], 3);
                    GridForce(end, 3, 120);
                }
                if (e->stateT <= 0) { e->state = 1; e->stateT = 0.8f; e->aux = 0; W.bossVolley = 0; }
            }
            break;
        case 1:   // aimed triple bursts at each player
            if (tg) SteerTo(e, Vector2Add(tg->pos, Vector2Scale(toT, -450)), 200, 110 * dk, dt);
            if (e->stateT <= 0) {
                for (int k = 0; k < 2; k++) {
                    Player *p = &W.pl[k];
                    if (!p->active || !p->alive) continue;
                    float a = atan2f(p->pos.y - e->pos.y, p->pos.x - e->pos.x);
                    for (int j = -1; j <= 1; j++) {
                        Vector2 d = VAng(a + j * 0.09f, 1);
                        EnemyFire(Vector2Add(e->pos, Vector2Scale(d, e->radius + 10)), d, 620 * dk, 10, (Color){ 120, 240, 255, 255 });
                    }
                }
                PlaySfx(SFX_ENEMYSHOT, 0.6f, 0.8f);
                e->stateT = 0.45f;
                if (++W.bossVolley >= 4 + S.coopDiff) { e->state = 2; e->stateT = 0.7f; e->aimDir = BigSpawnSpot(); PlaySfx(SFX_DASH, 0.6f, 0.5f); }
            }
            break;
        case 2:   // phased out (bullets pass through), then reappears with a ring
            e->vel = Vector2Scale(e->vel, 1 - 6 * dt);
            if (e->stateT <= 0) {
                e->pos = e->aimDir; e->vel = V2(0, 0);
                int n = 16 + 2 * S.coopDiff;
                for (int k = 0; k < n; k++) { Vector2 d = VAng(k * 2 * PI / n + e->angle, 1); EnemyFire(Vector2Add(e->pos, Vector2Scale(d, e->radius + 10)), d, 330 * dk, 11, E_COL[E_WARDEN]); }
                AddRing(e->pos, 400, 0.5f, 10, E_COL[E_WARDEN]); GridForce(e->pos, 40, 500); PlaySfx(SFX_BIGBOOM, 0.5f, 1.4f);
                e->state = 0; e->aux = 0; e->stateT = 1.1f; e->fireCD = frand() < 0.5f ? 1 : -1;
                e->shield = tg ? atan2f(tg->pos.y - e->pos.y, tg->pos.x - e->pos.x) + PI / WardenBeams() : 0;   // starts aimed between you
            }
            break;
    }
}

static int HydraPods(Enemy *h) {
    int hi = (int)(h - W.en), n = 0;
    for (int i = 0; i < MAX_ENEMIES; i++) if (W.en[i].active && W.en[i].type == E_POD && W.en[i].link == hi) n++;
    return n;
}

// HYDRA: armoured while its pods live. Kill the pods to expose the core, before they grow back.
static void HydraUpdate(Enemy *e, Player *tg, Vector2 toT, float dt) {
    float dk = CD()->speed;
    e->shield += dt * 0.6f * dk;
    e->angle -= dt * 0.3f;
    if (tg) SteerTo(e, Vector2Add(tg->pos, Vector2Scale(toT, -300)), 90, (e->state == 1 ? 40 : 70) * dk, dt);
    if (W.phase != PH_FIGHT) return;
    e->stateT -= dt;
    if (e->state == 0) {
        if (HydraPods(e) == 0 && e->stateT < 2.0f) {
            e->state = 1; e->stateT = 8.0f;
            AddText(V2(e->pos.x, e->pos.y - 110), "CORE EXPOSED", C_GOLD, 50, 1.5f);
            PlaySfx(SFX_STEEL, 0.8f, 0.6f); AddRing(e->pos, 300, 0.5f, 10, C_GOLD);
        }
    } else {
        e->fireCD -= dt;
        if (e->fireCD <= 0) {   // spiral while exposed
            for (int k = 0; k < 3; k++) { Vector2 d = VAng(e->angle * 6 + k * 2 * PI / 3, 1); EnemyFire(Vector2Add(e->pos, Vector2Scale(d, e->radius + 10)), d, 300 * dk, 10, E_COL[E_HYDRA]); }
            e->fireCD = 0.16f / dk;
        }
        if (e->stateT <= 0) {   // regrow
            e->aux = fmaxf(3, e->aux - 1);
            SpawnHydraPods(e, (int)e->aux);
            e->state = 0; e->stateT = 3.0f;
            AddText(V2(e->pos.x, e->pos.y - 110), "PODS REGROWN", E_COL[E_HYDRA], 44, 1.3f);
            PlaySfx(SFX_SPAWN, 0.8f, 0.6f);
        }
    }
}

static void PodUpdate(Enemy *e, Player *tg, Vector2 toT, float dt) {
    Enemy *h = (e->link >= 0) ? &W.en[e->link] : NULL;
    if (!h || !h->active || h->type != E_HYDRA) { e->hp = 0; KillEnemy(e, -2); return; }
    float r = 170 + 30 * sinf(W.time * 1.3f + e->aux);
    Vector2 want = Vector2Add(h->pos, VAng(h->shield + e->aux, r));
    e->vel = Vector2Scale(Vector2Subtract(want, e->pos), 8);
    e->angle = atan2f(toT.y, toT.x);
    e->fireCD -= dt;
    if (e->fireCD <= 0 && tg && W.phase == PH_FIGHT) {
        EnemyFire(Vector2Add(e->pos, Vector2Scale(toT, e->radius + 6)), toT, 420 * CD()->speed, 9, E_COL[E_POD]);
        PlaySfx(SFX_ENEMYSHOT, 0.25f, 1.3f);
        e->fireCD = frange(2.2f, 3.2f) / CD()->speed;
    }
}

// BRUTE: armour plate on the front. Get round the side or behind it. Charges.
static void BruteUpdate(Enemy *e, Player *tg, Vector2 toT, float td, float dt) {
    float dk = CD()->speed;
    e->stateT -= dt;
    if (e->state == 0) {
        Vector2 dir = toT;
        if (tg && W.nWalls > 0 && !LineOfSight(e->pos, tg->pos)) { Vector2 fd = FlowDir(e->pos); if (fd.x != 0 || fd.y != 0) dir = fd; }
        SteerTo(e, Vector2Add(e->pos, Vector2Scale(dir, 100)), 500, 105 * dk, dt);
        float want = atan2f(toT.y, toT.x);
        e->angle += Clamp(AngDiff(e->angle, want), -1.3f * dt, 1.3f * dt);   // turns slowly, so flank it
        if (tg && e->stateT <= 0 && td < 650 && LineOfSight(e->pos, tg->pos) && W.phase == PH_FIGHT) {
            e->state = 1; e->stateT = 0.85f; e->aimDir = VAng(e->angle, 1); PlaySfx(SFX_RUMBLE, 0.6f, 1.0f);
        }
    } else if (e->state == 1) {
        e->vel = Vector2Scale(e->vel, 1 - 8 * dt);
        if (e->stateT > 0.25f) { float want = atan2f(toT.y, toT.x); e->angle += Clamp(AngDiff(e->angle, want), -2.0f * dt, 2.0f * dt); }
        e->aimDir = VAng(e->angle, 1);
        if (e->stateT <= 0) { e->state = 2; e->stateT = 0.7f; e->vel = Vector2Scale(e->aimDir, 780 * dk); PlaySfx(SFX_DASH, 0.7f, 0.5f); }
    } else {
        GridForce(e->pos, 5, 200);
        if (frand() < 0.7f) Emit(PK_SPARK, e->pos, Vector2Scale(e->vel, -0.3f), 0.3f, 4, E_COL[E_BRUTE], 3);
        if (e->stateT <= 0) {   // stomp: a ring of shots when the charge ends
            int n = 10 + 2 * S.coopDiff;
            for (int k = 0; k < n; k++) { Vector2 d = VAng(k * 2 * PI / n, 1); EnemyFire(Vector2Add(e->pos, Vector2Scale(d, e->radius + 8)), d, 300 * dk, 10, E_COL[E_BRUTE]); }
            PlaySfx(SFX_BIGBOOM, 0.4f, 1.5f); AddRing(e->pos, 250, 0.4f, 8, E_COL[E_BRUTE]);
            e->state = 0; e->stateT = frange(2.5f, 3.5f) / dk;
        }
    }
}

static inline bool TwinBeamOn(void) { return fmodf(W.time, 4.0f) < 2.5f; }
static inline bool TwinBeamWarn(void) { return fmodf(W.time, 4.0f) > 3.3f; }

// TWINS: a pair that orbit each other with a laser between them. Kill one and the other goes berserk.
static void TwinUpdate(Enemy *e, Player *tg, Vector2 toT, float dt) {
    float dk = CD()->speed;
    Enemy *o = (e->link >= 0) ? &W.en[e->link] : NULL;
    bool paired = o && o->active && o->type == E_TWIN && o->link == (int)(e - W.en);
    e->angle += dt * 3;
    if (paired) {
        Vector2 mid = Vector2Scale(Vector2Add(e->pos, o->pos), 0.5f);
        if (tg) { Vector2 d = Vector2Subtract(tg->pos, mid); float L = Vector2Length(d); if (L > 1) mid = Vector2Add(mid, Vector2Scale(d, 75 * dk * dt / L)); }
        e->shield += dt * 1.3f * dk;
        float r = 190 + 80 * sinf(W.time * 0.7f);
        Vector2 want = Vector2Add(mid, VAng(e->shield, r));
        e->vel = Vector2Scale(Vector2Subtract(want, e->pos), 6);
        float sp = Vector2Length(e->vel); if (sp > 650) e->vel = Vector2Scale(e->vel, 650 / sp);
        if (W.phase == PH_FIGHT && TwinBeamOn() && e < o) BeamHurt(e->pos, o->pos, 8);
    } else {
        if (e->aux == 0) { e->aux = 1; AddText(V2(e->pos.x, e->pos.y - 60), "BERSERK", E_COL[E_TWIN], 44, 1.2f); PlaySfx(SFX_RUMBLE, 0.6f, 1.4f); e->fireCD = 1; }
        if (tg) SteerTo(e, tg->pos, 600, 230 * dk, dt);
        e->fireCD -= dt;
        if (e->fireCD <= 0 && W.phase == PH_FIGHT) {
            int n = 12 + 2 * S.coopDiff;
            for (int k = 0; k < n; k++) { Vector2 d = VAng(k * 2 * PI / n + e->angle, 1); EnemyFire(Vector2Add(e->pos, Vector2Scale(d, e->radius + 8)), d, 340 * dk, 10, E_COL[E_TWIN]); }
            PlaySfx(SFX_ENEMYSHOT, 0.5f, 0.9f);
            e->fireCD = 1.6f / dk;
        }
    }
}

// HIVE: hangs back and keeps pumping out swarmers
static void HiveUpdate(Enemy *e, Player *tg, Vector2 toT, float td, float dt) {
    float dk = CD()->speed;
    e->angle += dt * 0.8f;
    if (tg) {
        Vector2 dir = toT;
        if (W.nWalls > 0 && !LineOfSight(e->pos, tg->pos)) { Vector2 fd = FlowDir(e->pos); if (fd.x != 0 || fd.y != 0) dir = fd; td = 900; }
        SteerTo(e, Vector2Add(e->pos, Vector2Scale(dir, td > 550 ? 100 : -100)), 300, 60 * dk, dt);
    }
    if (W.phase != PH_FIGHT) return;
    e->stateT -= dt * (e->hp < e->maxHp * 0.5f ? 1.5f : 1.0f);
    e->fireCD -= dt;
    if (e->stateT <= 0 && CountEnemies() < 90) {
        int n = 3 + S.coopDiff;
        for (int k = 0; k < n; k++) {
            Enemy *m = SpawnEnemy(k == 0 && W.wave >= 15 ? E_DODGER : E_SEEKER, Vector2Add(e->pos, VAng(e->angle + k * 2 * PI / n, e->radius + 20)), 0.2f);
            if (m) m->vel = VAng(e->angle + k * 2 * PI / n, 320);
        }
        PlaySfx(SFX_SPAWN, 0.5f, 1.2f); AddRing(e->pos, 160, 0.35f, 6, E_COL[E_HIVE]);
        e->stateT = 3.2f / dk;
    }
    if (e->fireCD <= 0) {
        int n = 10;
        for (int k = 0; k < n; k++) { Vector2 d = VAng(k * 2 * PI / n - e->angle, 1); EnemyFire(Vector2Add(e->pos, Vector2Scale(d, e->radius + 8)), d, 260 * dk, 10, E_COL[E_HIVE]); }
        e->fireCD = 4.0f / dk;
    }
}

static void EnemiesUpdate(float dt) {
    float baseSpeed = (1.0f + fminf(W.wave * 0.025f, 0.45f)) * CD()->speed;
    for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy *e = &W.en[i];
        if (!e->active) continue;
        if (e->spawnT > 0) { e->spawnT -= dt; continue; }
        float speedScale = baseSpeed * (e->elite ? 1.2f : 1.0f);
        e->t += dt; e->hitFlash = Approach(e->hitFlash, 0, dt * 6);
        float td; Player *tg = NearestPlayer(e->pos, &td);
        Vector2 toT = tg ? Vector2Normalize(Vector2Subtract(tg->pos, e->pos)) : V2(0, 0);
        float bounce = 0.4f;
        switch (e->type) {
            case E_DRIFTER: {
                float sp = Vector2Length(e->vel);
                if (sp < 1) e->vel = VAng(frange(0, 6.28f), 130);
                else e->vel = Vector2Scale(e->vel, (130 * speedScale) / sp);
                e->angle += 2 * dt; bounce = 1.0f;
            } break;
            case E_SEEKER: case E_MINI: case E_SPLITTER: case E_DODGER: {
                float maxSp = (e->type == E_SEEKER ? 250 : e->type == E_MINI ? 330 : e->type == E_SPLITTER ? 150 : 225) * speedScale;
                Vector2 dir = toT;
                if (tg && W.nWalls > 0 && !LineOfSight(e->pos, tg->pos)) {
                    Vector2 fd = FlowDir(e->pos);
                    if (fd.x != 0 || fd.y != 0) dir = fd;
                }
                if (e->type == E_MINI || e->type == E_SPLITTER) dir = Vector2Normalize(Vector2Add(dir, Vector2Scale(VPerp(toT), sinf(e->t * 5 + i) * 0.6f)));
                e->vel = Vector2Add(e->vel, Vector2Scale(dir, 1000 * dt));
                float sp = Vector2Length(e->vel); if (sp > maxSp) e->vel = Vector2Scale(e->vel, maxSp / sp);
                e->angle += (e->type == E_SEEKER ? 5 : 2) * dt;
                if (e->type == E_DODGER) {
                    e->dodgeCD -= dt;
                    if (e->dodgeCD <= 0) {
                        for (int b = 0; b < MAX_BULLETS; b++) {
                            Bullet *bl = &W.bullets[b];
                            if (!bl->active || bl->owner > 1) continue;
                            Vector2 rel = Vector2Subtract(e->pos, bl->pos);
                            float d = Vector2Length(rel);
                            if (d < 190 && Vector2DotProduct(rel, bl->vel) > 0) {
                                Vector2 side = VPerp(Vector2Normalize(bl->vel));
                                if (Vector2DotProduct(side, rel) < 0) side = Vector2Negate(side);
                                e->vel = Vector2Add(e->vel, Vector2Scale(side, 650)); e->dodgeCD = 0.55f;
                                break;
                            }
                        }
                    }
                }
            } break;
            case E_GUNNER: {
                if (tg) {
                    float want = 430;
                    if (W.nWalls > 0 && !LineOfSight(e->pos, tg->pos)) { Vector2 fd = FlowDir(e->pos); if (fd.x != 0 || fd.y != 0) toT = fd; td = want + 200; }
                    Vector2 desire = Vector2Add(Vector2Scale(toT, (td - want) / 200.0f), Vector2Scale(VPerp(toT), 0.7f * (i & 1 ? 1 : -1)));
                    e->vel = Vector2Add(e->vel, Vector2Scale(desire, 500 * dt));
                    float sp = Vector2Length(e->vel); if (sp > 170) e->vel = Vector2Scale(e->vel, 170 / sp);
                    e->angle = atan2f(toT.y, toT.x);
                    e->fireCD -= dt;
                    if (e->fireCD <= 0 && W.phase == PH_FIGHT) {
                        e->fireCD = fmaxf(1.1f, 2.6f - W.wave * 0.07f) / CD()->speed * (e->elite ? 0.6f : 1.0f);
                        if (LineOfSight(e->pos, tg->pos)) EnemyShoot(e, tg);
                    }
                }
            } break;
            case E_CHARGER: {
                // 0 stalk, 1 wind up (locks on), 2 dash
                e->stateT -= dt;
                if (e->state == 0) {
                    Vector2 dir = toT;
                    if (tg && W.nWalls > 0 && !LineOfSight(e->pos, tg->pos)) { Vector2 fd = FlowDir(e->pos); if (fd.x != 0 || fd.y != 0) dir = fd; }
                    e->vel = Vector2Add(e->vel, Vector2Scale(dir, 700 * dt));
                    float sp = Vector2Length(e->vel), mx = 150 * speedScale; if (sp > mx) e->vel = Vector2Scale(e->vel, mx / sp);
                    e->angle = atan2f(e->vel.y, e->vel.x);
                    if (tg && e->stateT <= 0 && td < 560 && LineOfSight(e->pos, tg->pos)) {
                        e->state = 1; e->stateT = 0.7f; e->aimDir = toT;
                        PlaySfx(SFX_RUMBLE, 0.3f, 1.6f);
                    }
                } else if (e->state == 1) {
                    e->vel = Vector2Scale(e->vel, 1 - 8 * dt);
                    if (e->stateT > 0.2f && tg) e->aimDir = toT;
                    e->angle = atan2f(e->aimDir.y, e->aimDir.x);
                    if (e->stateT <= 0) { e->state = 2; e->stateT = 0.55f; e->vel = Vector2Scale(e->aimDir, 950 * (e->elite ? 1.15f : 1)); PlaySfx(SFX_DASH, 0.4f, 0.7f); }
                } else {
                    if (frand() < 0.8f) Emit(PK_SPARK, e->pos, Vector2Scale(e->vel, -0.3f), 0.3f, 3, E_COL[E_CHARGER], 3);
                    if (e->stateT <= 0) { e->state = 0; e->stateT = frange(1.0f, 1.6f); }
                }
                bounce = 0.2f;
            } break;
            case E_SNIPER: {
                // keeps its distance, paints you with a laser, then fires one very fast round
                e->fireCD -= dt;
                if (e->state == 0) {
                    if (tg) {
                        float want = 650;
                        Vector2 dir = toT;
                        bool los = LineOfSight(e->pos, tg->pos);
                        if (W.nWalls > 0 && !los) { Vector2 fd = FlowDir(e->pos); if (fd.x != 0 || fd.y != 0) dir = fd; td = want + 300; }
                        Vector2 desire = Vector2Add(Vector2Scale(dir, Clamp((td - want) / 200.0f, -1.5f, 1.5f)), Vector2Scale(VPerp(dir), 0.5f * (i & 1 ? 1 : -1)));
                        e->vel = Vector2Add(e->vel, Vector2Scale(desire, 500 * dt));
                        float sp = Vector2Length(e->vel), mx = 190 * speedScale; if (sp > mx) e->vel = Vector2Scale(e->vel, mx / sp);
                        e->angle = atan2f(toT.y, toT.x);
                        if (e->fireCD <= 0 && los && W.phase == PH_FIGHT) { e->state = 1; e->stateT = 1.2f; e->aimDir = toT; PlaySfx(SFX_LASER, 0.25f, 2.0f); }
                    }
                } else {
                    e->vel = Vector2Scale(e->vel, 1 - 6 * dt);
                    e->stateT -= dt;
                    if (e->stateT > 0.3f && tg) {   // tracks you, then locks for the last 0.3s
                        float a = atan2f(e->aimDir.y, e->aimDir.x), want = atan2f(toT.y, toT.x);
                        a += Clamp(AngDiff(a, want), -2.2f * dt, 2.2f * dt); e->aimDir = VAng(a, 1);
                    }
                    e->angle = atan2f(e->aimDir.y, e->aimDir.x);
                    if (e->stateT <= 0) {
                        EnemyFire(Vector2Add(e->pos, Vector2Scale(e->aimDir, e->radius + 8)), e->aimDir, 1150 * CD()->speed, 8, (Color){ 255, 255, 255, 255 });
                        PlaySfx(SFX_RAIL, 0.35f, 1.6f);
                        Emit(PK_SPARK, e->pos, Vector2Scale(e->aimDir, 500), 0.2f, 4, WHITE, 3);
                        e->state = 0; e->fireCD = frange(2.6f, 3.4f) / CD()->speed * (e->elite ? 0.65f : 1);
                    }
                }
            } break;
            case E_BOSS: BossUpdate(e, tg, toT, td, dt); bounce = 0.6f; break;
            case E_WARDEN: WardenUpdate(e, tg, toT, dt); bounce = 0.5f; break;
            case E_HYDRA: HydraUpdate(e, tg, toT, dt); bounce = 0.5f; break;
            case E_POD: PodUpdate(e, tg, toT, dt); bounce = 0.3f; break;
            case E_BRUTE: BruteUpdate(e, tg, toT, td, dt); bounce = 0.3f; break;
            case E_TWIN: TwinUpdate(e, tg, toT, dt); bounce = 0.5f; break;
            case E_HIVE: HiveUpdate(e, tg, toT, td, dt); bounce = 0.6f; break;
            case E_WELL: {
                e->vel = Vector2Add(e->vel, Vector2Scale(toT, 30 * dt));
                float sp = Vector2Length(e->vel); if (sp > 45) e->vel = Vector2Scale(e->vel, 45 / sp);
                e->angle += dt * 1.5f;
                GridForceH(e->pos, -2.2f - sinf(e->t * 6) * 1.0f, 300, 0.05f);
                if (frand() < 0.5f) {
                    Vector2 q = Vector2Add(e->pos, VAng(frange(0, 6.28f), frange(120, 220)));
                    Vector2 v = Vector2Scale(Vector2Normalize(Vector2Subtract(e->pos, q)), 260);
                    Emit(PK_DOT, q, Vector2Add(v, Vector2Scale(VPerp(v), 0.6f)), 0.6f, 12, E_COL[E_WELL], 0.5f);
                }
                // pull other enemies in a little
                for (int k = 0; k < MAX_ENEMIES; k++) {
                    Enemy *o = &W.en[k];
                    if (k == i || !o->active || o->type == E_WELL || o->spawnT > 0) continue;
                    Vector2 to = Vector2Subtract(e->pos, o->pos); float d = Vector2Length(to);
                    if (d < 280) o->vel = Vector2Add(o->vel, Vector2Scale(to, 500 * dt / (d + 1)));
                }
                if (e->t > 15.0f) { // overload
                    for (int k = 0; k < 6; k++) {
                        Enemy *m = SpawnEnemy(E_MINI, e->pos, 0);
                        if (m) m->vel = VAng(k * 1.047f, 420);
                    }
                    e->score = 0; KillEnemy(e, -1);
                    AddText(e->pos, "OVERLOAD", E_COL[E_WELL], 44, 1.2f);
                    continue;
                }
            } break;
        }
        // separation
        if (e->type != E_WELL && e->type != E_DRIFTER && !IsBig(e->type)) {
            for (int k = i + 1; k < MAX_ENEMIES; k++) {
                Enemy *o = &W.en[k];
                if (!o->active || o->spawnT > 0 || o->type == E_WELL || IsBig(o->type)) continue;
                Vector2 d = Vector2Subtract(e->pos, o->pos);
                float rr = e->radius + o->radius, d2 = d.x * d.x + d.y * d.y;
                if (d2 < rr * rr && d2 > 0.01f) {
                    float dl = sqrtf(d2); Vector2 n = Vector2Scale(d, (rr - dl) / dl * 0.5f);
                    e->pos = Vector2Add(e->pos, n); o->pos = Vector2Subtract(o->pos, n);
                }
            }
        }
        e->pos = Vector2Add(e->pos, Vector2Scale(e->vel, dt));
        CollideWorld(&e->pos, &e->vel, e->radius, bounce);
        // contact with players
        for (int k = 0; k < 2; k++) {
            Player *p = &W.pl[k];
            if (!p->active || !p->alive) continue;
            if (Vector2Distance(p->pos, e->pos) < e->radius + PLAYER_R * 0.75f) {
                if (p->shieldT > 0 && e->type != E_WELL && !IsBig(e->type)) { KillEnemy(e, k); HurtPlayer(p, 1, toT, -1); break; }
                HurtPlayer(p, 1, Vector2Negate(toT), -1);
            }
        }
    }
}

static int PickEnemyType(int wave) {
    float w[E_COUNT] = { 0 };
    w[E_DRIFTER] = 3; w[E_SEEKER] = 4;
    if (wave >= 2) w[E_DODGER] = 2;
    if (wave >= 3) w[E_SPLITTER] = 2;
    if (wave >= 4) w[E_GUNNER] = 1.6f;
    if (wave >= 5) w[E_CHARGER] = 1.4f;
    int snipers = 0; for (int i = 0; i < MAX_ENEMIES; i++) if (W.en[i].active && W.en[i].type == E_SNIPER) snipers++;
    if (wave >= 8 && snipers < 2 + wave / 10) w[E_SNIPER] = 1.0f;
    int wells = 0; for (int i = 0; i < MAX_ENEMIES; i++) if (W.en[i].active && W.en[i].type == E_WELL) wells++;
    if (wave >= 6 && wells < 1 + wave / 8) w[E_WELL] = 0.8f;
    float tot = 0; for (int i = 0; i < E_COUNT; i++) tot += w[i];
    float r = frand() * tot;
    for (int i = 0; i < E_COUNT; i++) { r -= w[i]; if (r <= 0) return i; }
    return E_SEEKER;
}

static void StartWave(int n) {
    W.wave = n;
    W.toSpawn = (int)(fminf(18 + n * 8, 220) * (1 + 0.15f * (S.coopDiff - 1)));
    if (BossWave(n)) W.toSpawn = 24 + n;
    W.bossSpawned = false; W.miniSpawned = false; W.waveTotal = W.toSpawn;
    W.spawnT = 0.6f; W.waveKills = 0;
    W.phase = PH_WAVEINTRO; W.phaseT = 0;
    PlaySfx(SFX_WAVE, 0.6f, 1);
}

static void CoopSpawner(float dt) {
    W.spawnT -= dt;
    if (W.toSpawn <= 0 || W.spawnT > 0) return;
    if (CountEnemies() > 110) { W.spawnT = 0.5f; return; }
    int n = W.wave;
    if (BossWave(n) && !W.bossSpawned) {
        W.bossSpawned = true;
        SpawnBoss(BossForWave(n));
        if (BossNumber(n) >= 4) SpawnMiniBoss(MiniForWave(n + 7));   // second time round they bring an escort
        PlaySfx(SFX_RUMBLE, 1.0f, 0.5f); PlaySfx(SFX_WAVE, 0.8f, 0.6f);
        Flash(E_COL[E_BOSS], 0.4f); Kick(0.8f, 0.1f, 0.02f);
        W.spawnT = 6.0f;
        return;
    }
    if (MiniWave(n) && !W.miniSpawned && W.toSpawn <= W.waveTotal / 2) {
        W.miniSpawned = true;
        SpawnMiniBoss(MiniForWave(n));
        if (n >= 30) SpawnMiniBoss(MiniForWave(n + 10));
        W.spawnT = 3.0f;
        return;
    }
    bool swarm = SwarmWave(n);
    int type = swarm && frand() < 0.7f ? E_SEEKER : PickEnemyType(n);
    int size;
    if (type == E_WELL) size = 1;
    else if (type == E_SPLITTER || type == E_GUNNER) size = 1 + rand() % 2 + n / 6;
    else size = 4 + rand() % 4 + n / 2;
    if (swarm && type == E_SEEKER) size += 4;
    if (size > 16) size = 16;
    if (size > W.toSpawn) size = W.toSpawn;
    Vector2 c;
    if (swarm && type == E_SEEKER) {
        Vector2 corners[4] = { { AL + 90, AT + 90 }, { AR - 90, AT + 90 }, { AL + 90, AB - 90 }, { AR - 90, AB - 90 } };
        c = corners[rand() % 4];
    } else c = RandomFreeSpot(70, 380);
    for (int i = 0; i < size; i++) {
        Vector2 p = size == 1 ? c : Vector2Add(c, VAng(i * 2 * PI / size, 26 + size * 9));
        p.x = Clamp(p.x, AL + 30, AR - 30); p.y = Clamp(p.y, AT + 30, AB - 30);
        SpawnEnemy(type, p, type == E_WELL ? 1.3f : 0.8f + i * 0.04f);
    }
    W.toSpawn -= size;
    PlaySfx(SFX_SPAWN, 0.3f, type == E_WELL ? 0.6f : frange(0.9f, 1.2f));
    W.spawnT = fmaxf(0.25f, 1.3f - n * 0.08f) * frange(0.8f, 1.2f) * CD()->spawn * (BossWave(n) ? 3.0f : 1.0f);
}

//------------------------------------------------------------------ bullets
static void BulletsUpdate(float dt) {
    for (int i = 0; i < MAX_BULLETS; i++) {
        Bullet *b = &W.bullets[i];
        if (!b->active) continue;
        b->life -= dt; b->age += dt;
        if (b->life <= 0) { b->active = false; Emit(PK_DOT, b->pos, V2(0, 0), 0.2f, 26, b->col, 0); continue; }
        if (b->kind == BK_MISSILE) {
            Vector2 tgt = { 0 }; bool have = false; float bd = 1e9f;
            if (W.mode == MODE_VS) {
                Player *v = &W.pl[1 - b->owner];
                if (v->alive) { tgt = v->pos; have = true; }
            } else {
                for (int k = 0; k < MAX_ENEMIES; k++) {
                    Enemy *e = &W.en[k];
                    if (!e->active || e->spawnT > 0) continue;
                    float d = Vector2Distance(e->pos, b->pos);
                    if (d < bd) { bd = d; tgt = e->pos; have = true; }
                }
            }
            float sp = fminf(Vector2Length(b->vel) + 900 * dt, 960);
            float ang = atan2f(b->vel.y, b->vel.x);
            if (have && b->age > 0.15f) {
                Vector2 to = Vector2Subtract(tgt, b->pos);
                float want = atan2f(to.y, to.x);
                float turn = (W.mode == MODE_VS ? 3.4f : 6.0f) * dt;
                ang += Clamp(AngDiff(ang, want), -turn, turn);
            }
            b->vel = VAng(ang, sp);
            if (frand() < 0.7f) Emit(PK_SMOKE, b->pos, VAng(ang + PI + frange(-0.3f, 0.3f), 80), 0.5f, 22, b->col, 2);
        }
        // gravity
        if (W.hasWell && b->kind != BK_ENEMY) {
            Vector2 to = Vector2Subtract(WellPos(), b->pos);
            float d = Vector2Length(to);
            if (d < 50) { b->active = false; Burst(b->pos, 6, 50, 200, b->col, 0.3f, PK_SPARK); GridForce(WellPos(), -10, 200); continue; }
            float acc = 1.3e8f / (d * d + 20000);
            b->vel = Vector2Add(b->vel, Vector2Scale(to, acc * dt / d));
        }
        if (W.mode == MODE_COOP && b->kind != BK_ENEMY) {
            for (int k = 0; k < MAX_ENEMIES; k++) {
                Enemy *e = &W.en[k];
                if (!e->active || e->type != E_WELL || e->spawnT > 0) continue;
                Vector2 to = Vector2Subtract(e->pos, b->pos); float d = Vector2Length(to);
                if (d < 350) { float acc = 6e7f / (d * d + 20000); b->vel = Vector2Add(b->vel, Vector2Scale(to, acc * dt / (d + 1))); }
            }
        }
        bool dead = false;
        for (int sub = 0; sub < 2 && !dead; sub++) {
            b->pos = Vector2Add(b->pos, Vector2Scale(b->vel, dt * 0.5f));
            Vector2 oldV = b->vel;
            if (CollideWorld(&b->pos, &b->vel, b->radius, 1.0f)) {
                if (b->bounces > 0 && b->kind == BK_NORMAL) {
                    b->bounces--;
                    Burst(b->pos, 5, 80, 300, b->col, 0.25f, PK_SPARK);
                    PlaySfx(SFX_BOUNCE, 0.25f, frange(0.9f, 1.2f));
                } else {
                    b->active = false; dead = true;
                    Vector2 n = Vector2Normalize(Vector2Subtract(b->vel, oldV));
                    for (int s = 0; s < 8; s++) Emit(PK_SPARK, b->pos, Vector2Scale(Vector2Add(n, VAng(frange(0, 6.28f), 0.8f)), frange(150, 450)), 0.3f, 2, b->col, 4);
                    GridForce(b->pos, 5, 80);
                    if (b->kind == BK_MISSILE) { Explosion(b->pos, b->col, 0.3f); PlaySfx(SFX_EXPLODE, 0.25f, 1.6f); }
                }
            }
            if (dead) break;
            // hits
            if (b->kind == BK_ENEMY) {
                for (int k = 0; k < 2; k++) {
                    Player *p = &W.pl[k];
                    if (p->active && p->alive && Vector2Distance(p->pos, b->pos) < b->radius + PLAYER_R * 0.8f) {
                        HurtPlayer(p, 1, Vector2Normalize(b->vel), -1);
                        if (p->dashT <= 0 && p->invuln <= 0) { b->active = false; dead = true; }
                        break;
                    }
                }
            } else if (W.mode == MODE_VS) {
                Player *v = &W.pl[1 - b->owner];
                if (v->alive && Vector2Distance(v->pos, b->pos) < b->radius + PLAYER_R) {
                    if (v->dashT > 0 || v->invuln > 0 || v->spawnT > 0) continue;
                    HurtPlayer(v, b->dmg, Vector2Normalize(b->vel), b->owner);
                    b->active = false; dead = true;
                    if (b->kind == BK_MISSILE) Explosion(b->pos, b->col, 0.35f);
                }
            } else {
                for (int k = 0; k < MAX_ENEMIES; k++) {
                    Enemy *e = &W.en[k];
                    if (!e->active || e->spawnT > 0) continue;
                    float bd = Vector2Distance(e->pos, b->pos);
                    bool blocked = false;
                    if (e->type == E_BOSS && bd < e->radius + 26 + b->radius && bd > e->radius - 4 && BossShieldBlocks(e, b->pos)) blocked = true;
                    if (e->type == E_HYDRA && e->state == 0 && bd < e->radius + 18 + b->radius) blocked = true;
                    if (e->type == E_WARDEN && e->state == 2 && bd < e->radius + b->radius) blocked = true;   // phased out
                    if (e->type == E_BRUTE && bd < e->radius + 10 + b->radius && fabsf(AngDiff(e->angle, atan2f(b->pos.y - e->pos.y, b->pos.x - e->pos.x))) < 1.05f) blocked = true;
                    if (blocked) {
                        Vector2 n = Vector2Normalize(Vector2Subtract(b->pos, e->pos));
                        for (int s = 0; s < 6; s++) Emit(PK_SPARK, b->pos, Vector2Scale(Vector2Add(n, VAng(frange(0, 6.28f), 0.7f)), frange(200, 500)), 0.25f, 2, E_COL[e->type], 4);
                        PlaySfx(SFX_STEEL, 0.15f, frange(1.3f, 1.6f));
                        b->active = false; dead = true; break;
                    }
                    if (bd < e->radius + b->radius) {
                        e->hp -= b->dmg * (b->kind == BK_MISSILE ? 1.7f : 1.0f);
                        e->hitFlash = 1;
                        if (e->type != E_WELL && !IsBig(e->type)) e->vel = Vector2Add(e->vel, Vector2Scale(Vector2Normalize(b->vel), e->type == E_CHARGER && e->state == 2 ? 20 : 140));
                        else GridForce(e->pos, 4, 120);
                        if (b->owner < 2) W.pl[b->owner].hits++;
                        Burst(b->pos, 4, 80, 300, ColLerp(b->col, E_COL[e->type], 0.5f), 0.25f, PK_SPARK);
                        if (e->hp <= 0) KillEnemy(e, b->owner);
                        else PlaySfx(SFX_HIT, 0.15f, 1.8f);
                        if (b->kind == BK_MISSILE) Explosion(b->pos, b->col, 0.3f);
                        b->active = false; dead = true;
                        break;
                    }
                }
            }
        }
    }
}

//------------------------------------------------------------------ mode setup and flow
static void ClearDynamic(void) {
    memset(W.bullets, 0, sizeof(W.bullets));
    memset(W.en, 0, sizeof(W.en));
    memset(W.pu, 0, sizeof(W.pu));
    W.puTimer = 4.0f;
}

static void StartRound(void) {
    ClearDynamic();
    W.round++;
    W.phase = PH_COUNTDOWN; W.phaseT = 0; W.roundTime = 0;
    W.stormInset = 0; W.stormWarned = false;
    W.timeScale = 1; W.slowT = 0; W.camFocusW = 0; W.camZoom = 1;
    SpawnPlayer(&W.pl[0], V2(AL + 190, ACY), 0);
    SpawnPlayer(&W.pl[1], V2(AR - 190, ACY), PI);
    W.pl[0].dispHp = W.pl[1].dispHp = 10;
}

static void StartVersus(bool attract, int arena, int firstTo, bool p2cpu, int diff) {
    memset(&W, 0, sizeof(W));
    FxClear();
    GridInit();
    W.mode = MODE_VS; W.attract = attract; W.firstTo = firstTo; W.timeScale = 1; W.camZoom = 1;
    if (arena < 0 || arena >= NUM_ARENAS) { int pick[6] = { 0, 1, 2, 3, 5, 6 }; arena = pick[rand() % 6]; }   // random avoids the open field
    BuildArena(arena);
    InitPlayer(&W.pl[0], 0, attract, attract ? -1 : DeviceForPlayer(0), attract ? 1 + rand() % 2 : 1);
    int d2 = attract ? -1 : (p2cpu ? -1 : DeviceForPlayer(1));
    InitPlayer(&W.pl[1], 1, attract || p2cpu || d2 < 0, d2, attract ? 1 + rand() % 2 : diff);
    if (W.pl[0].dev < 0 && !attract) W.pl[0].dev = DEV_KB;
    StartRound();
}

static void StartCoop(bool p2, bool p2cpu) {
    memset(&W, 0, sizeof(W));
    FxClear();
    GridInit();
    W.mode = MODE_COOP; W.timeScale = 1; W.camZoom = 1;
    BuildCoopMap(0, 1);
    InitPlayer(&W.pl[0], 0, false, DeviceForPlayer(0) < 0 ? DEV_KB : DeviceForPlayer(0), 1);
    W.pl[0].maxHp = W.pl[0].hp = 5;
    if (p2) {
        int d2 = p2cpu ? -1 : DeviceForPlayer(1);
        InitPlayer(&W.pl[1], 1, p2cpu || d2 < 0, d2, S.coopDiff == 0 ? 2 : 1);   // wingman is sharper on casual
        W.pl[1].maxHp = W.pl[1].hp = 5;
        SpawnPlayer(&W.pl[1], V2(ACX + 120, ACY), -PI / 2);
    }
    SpawnPlayer(&W.pl[0], V2(ACX - 120, ACY), -PI / 2);
    W.lives = CD()->ships; W.mult = 1; W.score = 0; W.nextLife = 100000;
    W.puTimer = 6;
    StartWave(1);
}

static void VsPhaseUpdate(float dt, float realDt) {
    switch (W.phase) {
        case PH_COUNTDOWN: {
            int before = (int)W.phaseT;
            W.phaseT += realDt;
            int after = (int)W.phaseT;
            if (after != before && after < 3) PlaySfx(SFX_BEEP, 0.5f, 1);
            if (W.phaseT < realDt * 1.5f) PlaySfx(SFX_BEEP, 0.5f, 1);
            if (W.phaseT >= 3.0f) { W.phase = PH_FIGHT; W.phaseT = 0; PlaySfx(SFX_GO, 0.6f, 1); Flash(WHITE, 0.15f); GridForce(V2(ACX, ACY), 25, 900); }
        } break;
        case PH_FIGHT:
            W.roundTime += dt;
            if (W.roundTime > 45) {
                if (!W.stormWarned) {
                    W.stormWarned = true; PlaySfx(SFX_STORM, 0.7f, 1);
                    AddText(V2(ACX, ACY - 160), "SUDDEN DEATH", C_RED, 80, 2.4f);
                }
                W.stormInset = fminf(W.stormInset + 11 * dt, 430);
            }
            break;
        case PH_ROUNDEND:
            W.phaseT += realDt;
            if (W.phaseT > 1.6f) W.camFocusW = Approach(W.camFocusW, 0, realDt * 1.5f);
            if (W.phaseT > 3.2f) {
                Player *w = &W.pl[W.lastWinner];
                if (w->roundWins >= W.firstTo) {
                    W.phase = PH_MATCHEND; W.phaseT = 0;
                    if (!W.attract) {
                        VSS.matches++;
                        if (W.lastWinner == 0) VSS.winsP1++; else VSS.winsP2++;
                        SaveData();
                    }
                    PlaySfx(SFX_FANFARE, 0.7f, 1);
                    A.endSel = 0;
                } else StartRound();
            }
            break;
        case PH_MATCHEND:
            W.phaseT += realDt;
            if (W.attract && W.phaseT > 3.5f) A.attractT = 999;
            break;
    }
}

static void CoopPhaseUpdate(float dt, float realDt) {
    switch (W.phase) {
        case PH_WAVEINTRO:
            W.phaseT += realDt;
            if (W.phaseT > 1.8f) { W.phase = PH_FIGHT; W.phaseT = 0; }
            break;
        case PH_FIGHT:
            CoopSpawner(dt);
            if (W.toSpawn <= 0 && CountEnemies() == 0) {
                W.phase = PH_WAVECLEAR; W.phaseT = 0;
                long bonus = 1000L * W.wave;
                W.score += bonus; CreditScore(-2, bonus);
                char buf[40]; snprintf(buf, sizeof(buf), "WAVE BONUS %ld", bonus);
                AddText(V2(ACX, ACY + 60), buf, C_GOLD, 48, 2.0f);
                PlaySfx(SFX_POWERUP, 0.6f, 0.8f);
                for (int i = 0; i < MAX_BULLETS; i++) if (W.bullets[i].kind == BK_ENEMY) W.bullets[i].active = false;
                CoopBeginMapChange();
            }
            break;
        case PH_WAVECLEAR:
            W.phaseT += realDt;
            if (W.phaseT > 2.2f) StartWave(W.wave + 1);
            break;
        case PH_GAMEOVER:
            W.phaseT += realDt;
            break;
    }
    CoopMapsUpdate(dt, realDt);
    // a partner who's out for good comes back as soon as the team has a spare ship again
    if (W.phase != PH_GAMEOVER && W.lives > 0) {
        for (int k = 0; k < 2; k++) {
            Player *p = &W.pl[k], *m = &W.pl[1 - k];
            if (!p->active || !p->out || !m->active || !m->alive) continue;
            p->out = false; W.lives--; p->respawnT = 1.5f;
            AddText(V2(ACX, ACY - 120), k == 0 ? "CYAN IS BACK" : "MAGENTA IS BACK", p->col, 54, 1.8f);
            PlaySfx(SFX_LIFE, 0.6f, 1.2f);
            Rumble(p->dev, 0.4f, 0.6f, 250);
            break;
        }
    }
    if (W.phase != PH_GAMEOVER) {
        bool anyAlive = false, anyPending = false;
        for (int k = 0; k < 2; k++) {
            Player *p = &W.pl[k];
            if (!p->active) continue;
            if (p->alive) anyAlive = true;
            else if (p->respawnT > 0) anyPending = true;
            else if (p->downed && W.lives > 0) anyPending = true;
        }
        if (!anyAlive && !anyPending) {
            W.phase = PH_GAMEOVER; W.phaseT = 0;
            for (int k = 0; k < 2; k++) if (W.pl[k].downed) { W.pl[k].downed = false; W.pl[k].out = true; Explosion(W.pl[k].pos, W.pl[k].col, 1.2f); }
            SlowMo(0.3f, 2.0f);
            PlaySfx(SFX_BIGBOOM, 0.7f, 0.7f);
            PlaySfx(SFX_LOSE, 0.6f, 1);
            A.endSel = 0;
        }
    }
}

static void JuiceUpdate(float realDt) {
    W.trauma = fmaxf(0, W.trauma - realDt * 1.3f);
    W.aberr *= expf(-5 * realDt); if (W.aberr > 0.03f) W.aberr = 0.03f;
    W.flashA *= expf(-7 * realDt);
    W.zoomPunch *= expf(-6 * realDt);
    if (W.slowT > 0) { W.slowT -= realDt; if (W.slowT <= 0) W.slowT = 0; }
    else W.timeScale = Approach(W.timeScale, 1, realDt * 2.5f);
    W.wellPulse += realDt;
}

static void WorldStep(float realDt) {
    JuiceUpdate(realDt);
    if (W.hitStop > 0) { W.hitStop -= realDt; FxUpdate(0, realDt); return; }
    float dt = realDt * W.timeScale;
    W.time += dt;
    GridUpdate(W.timeScale);
    bool shooter = W.mode == MODE_VS || W.mode == MODE_COOP;
    if (shooter) WallsUpdate();
    if (W.hasWell && shooter) GridForceH(WellPos(), -2.5f - 1.2f * sinf(W.wellPulse * 4), 330, 0.04f);
    for (int k = 0; k < 2; k++) {
        Player *p = &W.pl[k];
        if (!p->active) continue;
        p->inPrev = p->in;
        if (p->cpu) { if (shooter) AIThink(p, dt); }
        else if (p->dev >= 0) p->in = pads[p->dev].cur;
        else memset(&p->in, 0, sizeof(p->in));
        if (!shooter) continue;
        if (W.phase == PH_COUNTDOWN || W.phase == PH_MATCHEND || (W.mode == MODE_COOP && W.phase == PH_GAMEOVER)) {
            memset(&p->in.btn, 0, sizeof(p->in.btn)); p->in.aimMag = 0;
            if (W.phase != PH_COUNTDOWN) p->in.move = V2(0, 0);
        }
    }
    if (W.mode == MODE_HOCKEY) { HockeyStep(dt, realDt); FxUpdate(dt, realDt); return; }
    if (W.mode == MODE_BREAKOUT) { BreakoutStep(dt, realDt); FxUpdate(dt, realDt); return; }
    if (W.mode == MODE_VS) VsPhaseUpdate(dt, realDt); else CoopPhaseUpdate(dt, realDt);
    PlayerUpdate(&W.pl[0], dt);
    PlayerUpdate(&W.pl[1], dt);
    // player vs player push
    if (W.pl[0].active && W.pl[1].active && W.pl[0].alive && W.pl[1].alive) {
        Vector2 d = Vector2Subtract(W.pl[1].pos, W.pl[0].pos);
        float l = Vector2Length(d);
        if (l < PLAYER_R * 2 && l > 0.01f) {
            Vector2 n = Vector2Scale(d, 1.0f / l), push = Vector2Scale(n, (PLAYER_R * 2 - l) * 0.5f);
            W.pl[0].pos = Vector2Subtract(W.pl[0].pos, push); W.pl[1].pos = Vector2Add(W.pl[1].pos, push);
            float rel = Vector2DotProduct(Vector2Subtract(W.pl[1].vel, W.pl[0].vel), n);
            if (rel < 0) {
                W.pl[0].vel = Vector2Add(W.pl[0].vel, Vector2Scale(n, rel * 0.9f));
                W.pl[1].vel = Vector2Subtract(W.pl[1].vel, Vector2Scale(n, rel * 0.9f));
                if (rel < -400) { PlaySfx(SFX_HIT, 0.3f, 1.6f); GridForce(Vector2Add(W.pl[0].pos, Vector2Scale(d, 0.5f)), 10, 140); Kick(0.15f, 0.02f, 0); }
            }
        }
    }
    if (W.mode == MODE_COOP) { EnemiesUpdate(dt); TetherUpdate(dt); }
    BulletsUpdate(dt);
    PowerUpsUpdate(dt);
    FxUpdate(dt, realDt);
}
