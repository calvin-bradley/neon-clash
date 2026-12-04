// NEON CLASH - co-op extras: map rotation with rising/sinking walls, flow-field pathing,
// healing tether, downed players and revives.

enum { CM_OPEN, CM_PILLARS, CM_GRID, CM_CROSS, CM_RING, CM_CORRIDORS, CM_BUNKERS, CM_CROSSFIRE,
       CM_SINGULARITY, CM_MAZE, CM_SHIFTING, CM_ZONE, CM_PISTONS, CM_ORBIT, CM_SWEEPER, CM_SLIDERS, CM_COUNT };
static const char *CM_NAMES[CM_COUNT] = { "OPEN FIELD", "PILLARS", "THE GRID", "CROSS", "RING", "CORRIDORS",
    "BUNKERS", "CROSSFIRE", "SINGULARITY", "MAZE", "SHIFTING WALLS", "CLOSING ZONE", "PISTONS", "ORBIT", "SWEEPER", "SLIDERS" };
static const Color CM_COL[CM_COUNT] = {
    { 120, 80, 255, 255 }, { 40, 200, 255, 255 }, { 40, 150, 255, 255 }, { 255, 200, 40, 255 },
    { 0, 255, 200, 255 }, { 255, 120, 40, 255 }, { 60, 255, 140, 255 }, { 255, 140, 30, 255 },
    { 255, 40, 120, 255 }, { 180, 255, 60, 255 }, { 255, 60, 220, 255 }, { 255, 60, 60, 255 },
    { 255, 220, 40, 255 }, { 0, 255, 200, 255 }, { 255, 90, 160, 255 }, { 90, 200, 255, 255 } };
static const int CM_TRACK[CM_COUNT] = { 0, 5, 0, 4, 4, 2, 5, 4, 3, 2, 6, 3, 2, 4, 6, 5 };

static const char *CoopMapName(int m) { return (m >= 0 && m < CM_COUNT) ? CM_NAMES[m] : ""; }


static void BuildCoopMap(int m, float rise) {
    W.nWalls = 0; W.hasWell = false; W.zoneMap = false;
    W.map = m;
    switch (m) {
        case CM_PILLARS:
            for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j += 2) AddWall(ACX + i * 560 - 35, ACY + j * 220 - 35, 70, 70);
            break;
        case CM_GRID: BuildArena(0); break;
        case CM_CROSS:
            AddWall(ACX - 300, ACY - 20, 600, 40);
            AddWall(ACX - 20, ACY - 230, 40, 460);
            break;
        case CM_RING:
            for (int i = 0; i < 8; i++) {
                float a = i * 2 * PI / 8 + PI / 8;
                AddWall(ACX + cosf(a) * 440 - 45, ACY + sinf(a) * 290 - 45, 90, 90);
            }
            break;
        case CM_CORRIDORS:
            AddWall(AL + 200, ACY - 190, ACX - 140 - (AL + 200), 36);
            AddWall(ACX + 140, ACY - 190, (AR - 200) - (ACX + 140), 36);
            AddWall(AL + 200, ACY + 154, ACX - 140 - (AL + 200), 36);
            AddWall(ACX + 140, ACY + 154, (AR - 200) - (ACX + 140), 36);
            break;
        case CM_BUNKERS: BuildArena(2); break;
        case CM_CROSSFIRE: BuildArena(1); break;
        case CM_SINGULARITY: BuildArena(3); break;
        case CM_MAZE:
            for (int sx = -1; sx <= 1; sx += 2) for (int sy = -1; sy <= 1; sy += 2) {
                float cx = ACX + sx * 560, cy = ACY + sy * 260;
                AddWall(cx - 150, cy - 18, 300, 36);
                AddWall(sx < 0 ? cx - 150 : cx + 114, sy < 0 ? cy : cy - 160, 36, 160);
            }
            AddWall(ACX - 230, ACY - 120, 36, 240);
            AddWall(ACX + 194, ACY - 120, 36, 240);
            break;
        case CM_SHIFTING:
            AddMovingWall(ACX - 440, ACY - 150, 40, 300, 1, 250, 0.22f, 0);
            AddMovingWall(ACX + 400, ACY - 150, 40, 300, 1, 250, 0.22f, PI);
            AddMovingWall(ACX - 200, ACY - 18, 400, 36, 0, 260, 0.15f, PI / 2);
            break;
        case CM_ZONE: W.zoneMap = true; break;
        case CM_PISTONS: BuildPistons(); break;
        case CM_ORBIT: BuildOrbit(); break;
        case CM_SWEEPER:
            AddMovingWall(AL, ACY - 18, (ACX - 150) - AL, 36, 1, 280, 0.05f, 0);
            AddMovingWall(ACX + 150, ACY - 18, AR - (ACX + 150), 36, 1, 280, 0.05f, 0);
            AddWall(AL + 300, ACY - 30, 60, 60); AddWall(AR - 360, ACY - 30, 60, 60);
            break;
        case CM_SLIDERS:
            for (int row = -1; row <= 1; row++) for (int i = 0; i < 4; i++)
                AddMovingWall(ACX - 570 + i * 380 - 30, ACY + row * 260 - 30, 60, 60, 0, 190, 0.12f, row == 0 ? PI : 0);
            break;
        default: break;
    }
    W.map = m;
    W.accent = W.accent.a ? W.accent : CM_COL[m];
    W.accentTarget = CM_COL[m];
    for (int i = 0; i < W.nWalls; i++) W.walls[i].rise = rise;
    W.track = CM_TRACK[m];
}

static int PickCoopMap(int wave) {
    if (wave <= 1 || wave % 5 == 0) return CM_OPEN;   // swarm and boss waves get room to move
    // moving-wall maps are listed twice so they come up more often
    int pool[40], n = 0;
    int t1[] = { CM_PILLARS, CM_GRID, CM_CROSS, CM_RING, CM_SLIDERS, CM_SLIDERS };
    int t2[] = { CM_CORRIDORS, CM_BUNKERS, CM_CROSSFIRE, CM_SINGULARITY, CM_SHIFTING, CM_SHIFTING, CM_PISTONS, CM_PISTONS, CM_ORBIT, CM_ORBIT };
    int t3[] = { CM_MAZE, CM_ZONE, CM_SWEEPER, CM_SWEEPER };
    for (int i = 0; i < 6; i++) pool[n++] = t1[i];
    if (wave >= 4) for (int i = 0; i < 10; i++) pool[n++] = t2[i];
    if (wave >= 8) for (int i = 0; i < 4; i++) pool[n++] = t3[i];
    for (int tries = 0; tries < 10; tries++) { int m = pool[rand() % n]; if (m != W.map) return m; }
    return pool[0];
}

static void CoopBeginMapChange(void) {
    int next = PickCoopMap(W.wave + 1);
    W.nextMap = next;
    if (next == W.map) { W.mapPhase = 0; return; }
    W.mapPhase = W.nWalls > 0 || W.hasWell ? 1 : 2;
    W.mapT = 0;
    if (W.mapPhase == 2) { BuildCoopMap(next, 0); PlaySfx(SFX_RUMBLE, 0.7f, 1); }
}

//------------------------------------------------------------------ flow field
#define FCELL 40
#define FW 47
#define FH 24
static unsigned short flowDist[FH][FW];
static bool flowBlocked[FH][FW];
static float flowTimer = 0;

static void FlowRebuild(void) {
    static int qx[FW * FH], qy[FW * FH];
    int head = 0, tail = 0;
    for (int j = 0; j < FH; j++) for (int i = 0; i < FW; i++) {
        Vector2 c = V2(AL + i * FCELL + FCELL * 0.5f, AT + j * FCELL + FCELL * 0.5f);
        flowBlocked[j][i] = PointBlocked(c, 14);
        flowDist[j][i] = 0xFFFF;
    }
    for (int k = 0; k < 2; k++) {
        Player *p = &W.pl[k];
        if (!p->active || !p->alive) continue;
        int i = (int)((p->pos.x - AL) / FCELL), j = (int)((p->pos.y - AT) / FCELL);
        if (i < 0 || j < 0 || i >= FW || j >= FH) continue;
        flowDist[j][i] = 0; qx[tail] = i; qy[tail] = j; tail++;
    }
    while (head < tail) {
        int i = qx[head], j = qy[head]; head++;
        unsigned short d = flowDist[j][i] + 1;
        int di[4] = { 1, -1, 0, 0 }, dj[4] = { 0, 0, 1, -1 };
        for (int n = 0; n < 4; n++) {
            int ni = i + di[n], nj = j + dj[n];
            if (ni < 0 || nj < 0 || ni >= FW || nj >= FH || flowBlocked[nj][ni] || flowDist[nj][ni] <= d) continue;
            flowDist[nj][ni] = d; qx[tail] = ni; qy[tail] = nj; tail++;
        }
    }
}

static Vector2 FlowDir(Vector2 pos) {
    int i = (int)((pos.x - AL) / FCELL), j = (int)((pos.y - AT) / FCELL);
    if (i < 0 || j < 0 || i >= FW || j >= FH) return V2(0, 0);
    unsigned short best = flowDist[j][i]; int bi = i, bj = j;
    for (int dj = -1; dj <= 1; dj++) for (int di = -1; di <= 1; di++) {
        if (!di && !dj) continue;
        int ni = i + di, nj = j + dj;
        if (ni < 0 || nj < 0 || ni >= FW || nj >= FH || flowBlocked[nj][ni]) continue;
        if (di && dj && (flowBlocked[j][ni] || flowBlocked[nj][i])) continue;  // no corner cutting
        if (flowDist[nj][ni] < best) { best = flowDist[nj][ni]; bi = ni; bj = nj; }
    }
    if (bi == i && bj == j) return V2(0, 0);
    Vector2 target = V2(AL + bi * FCELL + FCELL * 0.5f, AT + bj * FCELL + FCELL * 0.5f);
    return Vector2Normalize(Vector2Subtract(target, pos));
}

//------------------------------------------------------------------ map transitions and moving walls
static void CoopMapsUpdate(float dt, float realDt) {
    // closing zone
    if (W.zoneMap && W.phase == PH_FIGHT) {
        if (W.stormInset == 0) { PlaySfx(SFX_STORM, 0.6f, 1); AddText(V2(ACX, ACY - 160), "ZONE CLOSING", C_RED, 64, 2.0f); }
        W.stormInset = fminf(W.stormInset + 9 * dt, 360);
    } else if (!W.zoneMap || W.phase != PH_FIGHT) W.stormInset = Approach(W.stormInset, 0, realDt * 300);
    // accent colour drifts to the current map's theme
    W.accent = ColLerp(W.accent, W.accentTarget, realDt * 2.5f);
    // wall sink/rise animation between waves
    if (W.mapPhase == 1) {
        W.mapT += realDt;
        float k = 1 - W.mapT / 0.6f;
        for (int i = 0; i < W.nWalls; i++) W.walls[i].rise = fmaxf(0, k);
        if (W.mapT >= 0.6f) {
            BuildCoopMap(W.nextMap, 0);
            W.mapPhase = 2; W.mapT = 0;
            PlaySfx(SFX_RUMBLE, 0.7f, 1);
        }
    } else if (W.mapPhase == 2) {
        float before = W.mapT;
        W.mapT += realDt;
        float k = fminf(1, W.mapT / 0.9f);
        for (int i = 0; i < W.nWalls; i++) {
            W.walls[i].rise = k;
            if (before < 0.45f && W.mapT >= 0.45f) {
                Rectangle r = W.walls[i].r;
                Vector2 c = V2(r.x + r.width / 2, r.y + r.height / 2);
                GridForce(c, 30, 160 + fmaxf(r.width, r.height) * 0.6f);
                Burst(c, 20, 100, 500, W.accentTarget, 0.6f, PK_SPARK);
            }
        }
        if (before < 0.45f && W.mapT >= 0.45f) { Kick(0.3f, 0, 0.006f); if (W.hasWell) AddShock(WellPos(), 0.8f, 0.8f); }
        if (W.mapT >= 0.9f) W.mapPhase = 0;
    }
    // pathing field
    flowTimer -= dt;
    if (flowTimer <= 0) { flowTimer = 0.2f; if (W.nWalls > 0) FlowRebuild(); }
}

//------------------------------------------------------------------ tether
static bool TetherActive(void) {
    Player *a = &W.pl[0], *b = &W.pl[1];
    return a->active && b->active && a->alive && b->alive && Vector2Distance(a->pos, b->pos) < 340;
}

static void TetherUpdate(float dt) {
    if (!TetherActive()) { W.pl[0].healT = W.pl[1].healT = 0; return; }
    Player *a = &W.pl[0], *b = &W.pl[1];
    for (int k = 0; k < 2; k++) {
        Player *p = &W.pl[k];
        if (p->hp < p->maxHp) {
            p->healT += dt;
            if (p->healT >= CD()->heal) {
                p->healT = 0; p->hp += 1;
                PlaySfx(SFX_HEAL, 0.5f, 1 + k * 0.1f);
                Burst(p->pos, 18, 60, 260, C_GREEN, 0.6f, PK_DOT);
                AddRing(p->pos, 80, 0.4f, 5, C_GREEN);
                AddText(V2(p->pos.x, p->pos.y - 50), "+1", C_GREEN, 36, 0.9f);
            }
        } else p->healT = 0;
    }
    // zap anything crossing the beam
    W.tetherZap -= dt;
    Vector2 ab = Vector2Subtract(b->pos, a->pos); float len = Vector2Length(ab);
    if (len < 1) return;
    Vector2 d = Vector2Scale(ab, 1.0f / len);
    for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy *e = &W.en[i];
        if (!e->active || e->spawnT > 0) continue;
        Vector2 rel = Vector2Subtract(e->pos, a->pos);
        float t = Vector2DotProduct(rel, d);
        if (t < 0 || t > len) continue;
        if (Vector2Length(Vector2Subtract(rel, Vector2Scale(d, t))) < e->radius + 8) {
            e->hp -= (e->type == E_WELL || e->type == E_BOSS ? 1.5f : 3.0f) * dt; e->hitFlash = 0.6f;
            if (frand() < 0.4f) Emit(PK_SPARK, e->pos, VAng(frange(0, 6.28f), frange(150, 400)), 0.25f, 2, ColLerp(C_P1, C_P2, t / len), 4);
            if (W.tetherZap <= 0) { W.tetherZap = 0.12f; PlaySfx(SFX_ZAP, 0.25f, frange(0.9f, 1.2f)); }
            if (e->hp <= 0) KillEnemy(e, -2);
        }
    }
}

static void DrawTether(void) {
    if (W.mode != MODE_COOP || !TetherActive()) return;
    Player *a = &W.pl[0], *b = &W.pl[1];
    bool healing = a->hp < a->maxHp || b->hp < b->maxHp;
    Vector2 ab = Vector2Subtract(b->pos, a->pos); float len = Vector2Length(ab);
    Vector2 n = VPerp(Vector2Scale(ab, 1.0f / (len + 0.01f)));
    float fade = Clamp((340 - len) / 60, 0, 1);
    Vector2 prev = a->pos;
    int segs = 14;
    for (int s = 1; s <= segs; s++) {
        float t = (float)s / segs;
        float jit = (s == segs) ? 0 : sinf(A.t * 40 + s * 2.1f) * 7 + frange(-4, 4);
        Vector2 q = Vector2Add(Vector2Lerp(a->pos, b->pos, t), Vector2Scale(n, jit));
        Color c = ColLerp(C_P1, C_P2, t);
        if (healing) c = ColLerp(c, C_GREEN, 0.5f + 0.3f * sinf(A.t * 8));
        QLine(prev, q, 9, ColA(c, 0.22f * fade));
        QLine(prev, q, 3, ColA(c, 0.85f * fade));
        QLine(prev, q, 1.2f, ColA(WHITE, 0.7f * fade));
        prev = q;
    }
    if (healing) for (int k = 0; k < 3; k++) {
        float t = fmodf(A.t * 0.8f + k / 3.0f, 1);
        Glow(Vector2Lerp(a->pos, b->pos, t), 40, ColA(C_GREEN, 0.7f * fade));
    }
}

//------------------------------------------------------------------ downed / revive
static void DownPlayer(Player *v) {
    v->alive = false; v->downed = true; v->downT = CD()->down; v->reviveT = 0; v->deaths++;
    v->vel = V2(0, 0);
    Explosion(v->pos, v->col, 1.0f);
    AddRing(v->pos, 300, 0.7f, 10, v->col);
    AddShock(v->pos, 0.7f, 0.7f);
    GridForce(v->pos, 30, 360);
    Kick(0.6f, 0.08f, 0.015f);
    Flash(v->col, 0.25f);
    PlaySfx(SFX_DOWN, 0.8f, 1);
    PlaySfx(SFX_EXPLODE, 0.6f, 0.8f);
    Rumble(v->dev, 1, 1, 400);
    char buf[40]; snprintf(buf, sizeof(buf), "%s DOWN", v->idx == 0 ? "CYAN" : "MAGENTA");
    AddText(V2(v->pos.x, v->pos.y - 70), buf, v->col, 44, 1.6f);
    W.mult = 1; W.multKills = 0;
    v->weapon = W_BLASTER; v->shieldT = 0;
    for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy *e = &W.en[i];
        if (e->active && e->type != E_WELL && e->type != E_BOSS && Vector2Distance(e->pos, v->pos) < CD()->clearR) { Explosion(e->pos, E_COL[e->type], 0.5f); e->active = false; }
    }
    SlowMo(0.35f, 0.7f);
}

static void DownedUpdate(Player *p, float dt) {
    Player *mate = &W.pl[1 - p->idx];
    bool mateUp = mate->active && mate->alive;
    p->downT -= dt * (mateUp ? 1.0f : 2.5f);
    if (mateUp && Vector2Distance(mate->pos, p->pos) < 110) {
        p->reviveT += dt;
        if (frand() < 0.5f) Emit(PK_DOT, Vector2Lerp(mate->pos, p->pos, frand()), V2(0, 0), 0.4f, 18, C_GREEN, 0);
        if (p->reviveT >= CD()->revive) {
            p->downed = false; p->alive = true; p->hp = 3; p->invuln = 2.0f; p->spawnT = 0.3f;
            p->dashCD = 0; p->fireCD = 0.3f; p->hitFlash = 1;
            PlayerTrailReset(p);
            PlaySfx(SFX_REVIVE, 0.7f, 1);
            AddRing(p->pos, 200, 0.6f, 8, C_GREEN);
            Burst(p->pos, 40, 100, 500, C_GREEN, 0.7f, PK_SPARK);
            GridForce(p->pos, 20, 250);
            AddText(V2(p->pos.x, p->pos.y - 70), "REVIVED", C_GREEN, 44, 1.4f);
            W.score += 1000; CreditScore(mate->idx, 1000);
            Rumble(p->dev, 0.3f, 0.6f, 200); Rumble(mate->dev, 0.3f, 0.6f, 200);
            return;
        }
    } else p->reviveT = fmaxf(0, p->reviveT - dt * 0.5f);
    if (p->downT <= 0) {
        p->downed = false;
        if (W.lives > 0) {
            W.lives--; p->respawnT = 1.2f;
            AddText(V2(ACX, ACY - 120), "SHIP LAUNCHED", p->col, 44, 1.4f);
        } else {
            p->out = true; p->respawnT = -1;
            Explosion(p->pos, p->col, 1.2f);
            PlaySfx(SFX_BIGBOOM, 0.6f, 0.9f);
        }
    }
}

static void DrawDowned(Player *p) {
    if (!p->active || !p->downed) return;
    float blink = fmodf(A.t * 4, 1) < 0.5f ? 1 : 0.5f;
    Color grey = ColLerp(p->col, (Color){ 90, 90, 110, 255 }, 0.6f);
    Glow(p->pos, 120, ColA(p->col, 0.25f * blink));
    PolyLine(SHIP_PTS, 4, p->pos, p->angle, 1.25f, 3, ColA(grey, 0.9f), true);
    // bleed-out ring
    float k = Clamp(p->downT / CD()->down, 0, 1);
    int segs = (int)(40 * k);
    for (int s = 0; s < segs; s++) {
        float a = -PI / 2 + s * 2 * PI / 40;
        QLine(Vector2Add(p->pos, VAng(a, 52)), Vector2Add(p->pos, VAng(a + 2 * PI / 40 * 0.75f, 52)), 4, ColA(C_RED, 0.8f));
    }
    // revive progress
    if (p->reviveT > 0) {
        float r = Clamp(p->reviveT / CD()->revive, 0, 1);
        int rs = (int)(40 * r);
        for (int s = 0; s < rs; s++) {
            float a = -PI / 2 + s * 2 * PI / 40;
            QLine(Vector2Add(p->pos, VAng(a, 64)), Vector2Add(p->pos, VAng(a + 2 * PI / 40 * 0.75f, 64)), 6, C_GREEN);
        }
    }
}

static void DrawDownedText(Player *p) {
    if (!p->active || !p->downed) return;
    Player *mate = &W.pl[1 - p->idx];
    const char *s = (mate->active && mate->alive) ? "REVIVE ME" : (W.lives > 0 ? "RELAUNCHING" : "LAST SHIP");
    TxtC(fUI, s, p->pos.x, p->pos.y - 90, 30, ColA(WHITE, 0.6f + 0.4f * sinf(A.t * 8)));
}
