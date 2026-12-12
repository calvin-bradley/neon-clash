// NEON CLASH - Air Hockey: strikers in each half, puck physics, goals, twists, CPU

#define HK_MAX_PUCKS 4
#define HK_STRIKER_R 44.0f
#define HK_PUCK_R 26.0f
#define HK_GOAL_HALF 150.0f
#define HK_TRAIL 14

enum { HKP_BIG, HKP_WIDE, HKP_GHOST, HKP_MULTI, HKP_COUNT };
static const char *HKP_LETTER[HKP_COUNT] = { "B", "W", "G", "M" };
static const char *HKP_NAME[HKP_COUNT] = { "BIG STRIKER", "WIDE GOAL", "GHOST PUCK", "MULTI PUCK" };
static const Color HKP_COL[HKP_COUNT] = { { 90, 160, 255, 255 }, { 255, 170, 40, 255 }, { 200, 200, 255, 255 }, { 255, 240, 60, 255 } };

typedef struct {
    bool active;
    Vector2 pos, vel;
    float r, respawnT, age, slowT;
    int lastTouch;
    bool temp, mpWarned;
    Vector2 trail[HK_TRAIL]; int trailHead;
} Puck;

typedef struct {
    Puck pk[HK_MAX_PUCKS];
    int basePucks;
    int score[2], firstTo;
    float bigT[2], wideT[2], ghostT;
    bool well, powerups;
    struct { bool active; Vector2 pos; int type; float t, life; } pu[3];
    float puTimer;
    float topSpeed[2]; int hits[2], goals[2];
    int lastScorer;
    float aimOff[2]; float aiReTarget[2];
} Hockey;
static Hockey HK;

static float StrikerR(int k) { return HK_STRIKER_R * (HK.bigT[k] > 0 ? 1.5f : 1.0f); }
static float GoalHalf(int side) { return HK_GOAL_HALF * (HK.wideT[side] > 0 ? 1.6f : 1.0f); }   // side 0 = left goal (cyan defends)

static void HockeyPlacePuck(Puck *p, Vector2 pos) {
    p->active = true; p->pos = pos; p->vel = V2(0, 0); p->r = HK_PUCK_R; p->age = 0; p->lastTouch = -1; p->mpWarned = false;
    p->temp = false; p->respawnT = 0;   // a slot once used by a multi puck must come back as a normal puck
    for (int i = 0; i < HK_TRAIL; i++) p->trail[i] = pos;
    AddRing(pos, 120, 0.5f, 6, WHITE);
    GridForce(pos, 14, 200);
}

static void HockeyResetPositions(int servingTo) {
    W.pl[0].pos = V2(AL + 200, ACY); W.pl[1].pos = V2(AR - 200, ACY);
    W.pl[0].vel = W.pl[1].vel = V2(0, 0);
    for (int i = 0; i < HK_MAX_PUCKS; i++) { HK.pk[i].active = false; HK.pk[i].temp = false; HK.pk[i].respawnT = 0; }
    for (int i = 0; i < HK.basePucks; i++) {
        float x = servingTo < 0 ? ACX : (servingTo == 0 ? ACX - 260 : ACX + 260);
        float y = HK.basePucks == 1 ? ACY : ACY + (i - (HK.basePucks - 1) * 0.5f) * 220;
        HockeyPlacePuck(&HK.pk[i], V2(x, y));
    }
}

static void StartHockey(bool attract, int p2mode, int firstTo, int pucks, bool well, bool powerups) {
    memset(&W, 0, sizeof(W)); memset(&HK, 0, sizeof(HK));
    FxClear(); GridInit();
    W.mode = MODE_HOCKEY; W.attract = attract; W.timeScale = 1; W.camZoom = 1;
    W.accent = (Color){ 0, 220, 255, 255 }; W.track = 2;
    HK.firstTo = firstTo; HK.basePucks = pucks < 1 ? 1 : (pucks > 3 ? 3 : pucks); HK.well = well; HK.powerups = powerups;
    W.hasWell = well;
    InitPlayer(&W.pl[0], 0, attract, attract ? -1 : (DeviceForPlayer(0) < 0 ? DEV_KB : DeviceForPlayer(0)), attract ? 1 + rand() % 2 : 1);
    int d2 = (attract || p2mode != 0) ? -1 : DeviceForPlayer(1);
    InitPlayer(&W.pl[1], 1, attract || p2mode != 0 || d2 < 0, d2, attract ? 1 + rand() % 2 : (p2mode == 0 ? 1 : p2mode - 1));
    for (int k = 0; k < 2; k++) { W.pl[k].alive = true; HK.aimOff[k] = frange(-90, 90); }
    HockeyResetPositions(-1);
    HK.puTimer = 6;
    W.phase = PH_COUNTDOWN; W.phaseT = 0;
}

static void HockeyGoal(Puck *p, int side) {   // side = goal it went into (0 left, 1 right)
    int scorer = 1 - side;
    if (W.phase != PH_FIGHT) {   // a second puck going in during the goal celebration doesn't count
        Explosion(p->pos, WHITE, 0.5f); p->active = false; p->respawnT = 0;
        return;
    }
    HK.score[scorer]++; HK.goals[scorer]++; HK.lastScorer = scorer;
    Vector2 gp = V2(side == 0 ? AL : AR, Clamp(p->pos.y, ACY - GoalHalf(side), ACY + GoalHalf(side)));
    Color c = W.pl[scorer].col;
    Explosion(gp, c, 1.6f); Explosion(gp, WHITE, 0.6f);
    AddRing(gp, 600, 1.0f, 16, c); AddShock(gp, 1.2f, 1.0f);
    GridForce(gp, 60, 700); gridHeatCol = c;
    Flash(c, 0.35f); Kick(0.8f, 0.1f, 0.02f);
    PlaySfx(SFX_GOAL, 0.8f, 1); PlaySfx(SFX_BIGBOOM, 0.6f, 1.2f);
    Rumble(W.pl[scorer].dev, 0.4f, 0.8f, 300); Rumble(W.pl[side].dev, 1, 1, 400);
    p->active = false;
    bool matchWon = HK.score[scorer] >= HK.firstTo;
    if (matchWon) {
        W.phase = PH_ROUNDEND; W.phaseT = 0; W.lastWinner = scorer;
        SlowMo(0.2f, 1.4f); W.camFocus = gp; W.camFocusW = 1; W.camZoom = 1.2f;
    } else if (p->temp || HK.basePucks > 1) {
        if (!p->temp) p->respawnT = 1.5f;
        SlowMo(0.4f, 0.5f);
        AddText(V2(ACX, ACY - 160), "GOAL!", c, 90, 1.2f);
    } else {
        W.phase = PH_ROUNDEND; W.phaseT = 0; W.lastWinner = scorer;
        SlowMo(0.3f, 0.7f);
    }
}

static void HockeyStrikerHit(Puck *p, Player *s) {
    float R = StrikerR(s->idx);
    Vector2 d = Vector2Subtract(p->pos, s->pos);
    float dist = Vector2Length(d), min = R + p->r;
    if (dist >= min || dist < 0.001f) return;
    Vector2 n = Vector2Scale(d, 1.0f / dist);
    p->pos = Vector2Add(s->pos, Vector2Scale(n, min + 0.5f));
    Vector2 rel = Vector2Subtract(p->vel, s->vel);
    float vn = Vector2DotProduct(rel, n);
    if (vn < 0) {
        p->vel = Vector2Subtract(p->vel, Vector2Scale(n, vn * 1.9f));
        float sp = Vector2Length(p->vel);
        if (sp > 2600) { p->vel = Vector2Scale(p->vel, 2600 / sp); sp = 2600; }
        float impact = -vn;
        p->lastTouch = s->idx; HK.hits[s->idx]++;
        if (sp > HK.topSpeed[s->idx]) HK.topSpeed[s->idx] = sp;
        PlaySfx(SFX_PUCK, Clamp(0.25f + impact / 2500, 0.2f, 0.9f), Clamp(0.8f + impact / 3000, 0.8f, 1.4f));
        Vector2 cp = Vector2Add(s->pos, Vector2Scale(n, R));
        Burst(cp, 6 + (int)(impact / 150), 100, 300 + impact * 0.3f, s->col, 0.35f, PK_SPARK);
        GridForce(cp, 6 + impact / 120, 160);
        Rumble(s->dev, Clamp(impact / 2500, 0.1f, 0.8f), 0.3f, 80);
        if (impact > 1500) { Kick(0.25f, 0.03f, 0.006f); AddRing(cp, 120, 0.3f, 6, WHITE); }
    }
}

static void HockeyPuckStep(Puck *p, float dt) {
    // gravity well bends the puck
    if (HK.well) {   // a vortex: pulls in from range, swirls, and spits the puck back out of the core
        Vector2 to = Vector2Subtract(V2(ACX, ACY), p->pos); float d = Vector2Length(to) + 0.01f;
        Vector2 n = Vector2Scale(to, 1.0f / d);
        float radial = d > 120 ? 4.0e7f / (d * d + 40000) : -(120 - d) * 16;
        float swirl = d < 340 ? 560 * (1 - d / 340) : 0;
        p->vel = Vector2Add(p->vel, Vector2Add(Vector2Scale(n, radial * dt), Vector2Scale(VPerp(n), swirl * dt)));
    }
    p->vel = Vector2Scale(p->vel, expf(-0.16f * dt));
    p->pos = Vector2Add(p->pos, Vector2Scale(p->vel, dt));
    float r = p->r;
    if (p->pos.y < AT + r) { p->pos.y = AT + r; if (p->vel.y < 0) { p->vel.y = -p->vel.y * 0.92f; PlaySfx(SFX_BOUNCE, Clamp(fabsf(p->vel.y) / 3000, 0.05f, 0.4f), 0.8f); GridForce(p->pos, 6, 120); } }
    if (p->pos.y > AB - r) { p->pos.y = AB - r; if (p->vel.y > 0) { p->vel.y = -p->vel.y * 0.92f; PlaySfx(SFX_BOUNCE, Clamp(fabsf(p->vel.y) / 3000, 0.05f, 0.4f), 0.8f); GridForce(p->pos, 6, 120); } }
    for (int side = 0; side < 2; side++) {
        float gx = side == 0 ? AL : AR, gh = GoalHalf(side);
        bool inMouth = fabsf(p->pos.y - ACY) < gh - r * 0.4f;
        bool past = side == 0 ? p->pos.x < gx + r : p->pos.x > gx - r;
        if (!past) continue;
        if (inMouth) {
            if (side == 0 ? p->pos.x < gx - r : p->pos.x > gx + r) { HockeyGoal(p, side); return; }
        } else {
            p->pos.x = side == 0 ? gx + r : gx - r;
            if (side == 0 ? p->vel.x < 0 : p->vel.x > 0) { p->vel.x = -p->vel.x * 0.92f; PlaySfx(SFX_BOUNCE, Clamp(fabsf(p->vel.x) / 3000, 0.05f, 0.4f), 0.8f); GridForce(p->pos, 6, 120); }
        }
        // posts
        for (int s = -1; s <= 1; s += 2) {
            Vector2 post = V2(gx, ACY + s * gh);
            Vector2 d = Vector2Subtract(p->pos, post); float dl = Vector2Length(d);
            if (dl < r + 10 && dl > 0.01f) {
                Vector2 n = Vector2Scale(d, 1 / dl);
                p->pos = Vector2Add(post, Vector2Scale(n, r + 10));
                float vn = Vector2DotProduct(p->vel, n);
                if (vn < 0) { p->vel = Vector2Subtract(p->vel, Vector2Scale(n, vn * 1.85f)); PlaySfx(SFX_STEEL, 0.4f, 1.2f); Burst(post, 10, 100, 400, WHITE, 0.3f, PK_SPARK); }
            }
        }
    }
    for (int k = 0; k < 2; k++) HockeyStrikerHit(p, &W.pl[k]);
}

static void HockeyStrikerUpdate(Player *s, float dt) {
    PadRaw *in = &s->in, *pv = &s->inPrev;
    int k = s->idx; float R = StrikerR(k);
    s->dashCD -= dt; s->hitFlash = Approach(s->hitFlash, 0, dt * 4);
    bool dashPress = (in->btn[BTN_A] && !pv->btn[BTN_A]) || (in->btn[BTN_LB] && !pv->btn[BTN_LB]) || (in->btn[BTN_LT] && !pv->btn[BTN_LT]) ||
                     (in->btn[BTN_RT] && !pv->btn[BTN_RT]) || (in->btn[BTN_RB] && !pv->btn[BTN_RB]);
    if (dashPress && s->dashCD <= 0 && W.phase == PH_FIGHT) {
        Vector2 dd = Vector2Length(in->move) > 0.2f ? Vector2Normalize(in->move) : (k == 0 ? V2(1, 0) : V2(-1, 0));
        s->dashDir = dd; s->dashT = 0.12f; s->dashCD = 0.65f; s->vel = Vector2Scale(dd, 2100);
        PlaySfx(SFX_DASH, 0.45f, 1.1f); AddRing(s->pos, 80, 0.25f, 5, s->col); s->dashes++;
    }
    if (s->dashT > 0) { s->dashT -= dt; Emit(PK_DOT, s->pos, V2(0, 0), 0.3f, 80, ColA(s->col, 0.5f), 0); }
    else {
        Vector2 target = Vector2Scale(in->move, 980);
        s->vel = Vector2Add(s->vel, Vector2Scale(Vector2Subtract(target, s->vel), 1 - expf(-16 * dt)));
    }
    s->pos = Vector2Add(s->pos, Vector2Scale(s->vel, dt));
    float minX = k == 0 ? AL + R : ACX + R, maxX = k == 0 ? ACX - R : AR - R;
    if (s->pos.x < minX) { s->pos.x = minX; if (s->vel.x < 0) s->vel.x = 0; }
    if (s->pos.x > maxX) { s->pos.x = maxX; if (s->vel.x > 0) s->vel.x = 0; }
    if (s->pos.y < AT + R) { s->pos.y = AT + R; if (s->vel.y < 0) s->vel.y = 0; }
    if (s->pos.y > AB - R) { s->pos.y = AB - R; if (s->vel.y > 0) s->vel.y = 0; }
    if (Vector2Length(s->vel) > 200 && frand() < 0.5f) Emit(PK_DOT, s->pos, Vector2Scale(s->vel, -0.1f), 0.25f, 30, ColA(s->col, 0.5f), 3);
    s->trailTimer += dt;
    if (s->trailTimer > 0.016f) { s->trailTimer = 0; s->trailHead = (s->trailHead + 1) % TRAIL_LEN; s->trail[s->trailHead] = s->pos; }
}

// predict where a puck crosses x = targetX, folding bounces off the side rails
static float HockeyPredictY(Puck *p, float targetX) {
    if (fabsf(p->vel.x) < 30) return p->pos.y;
    float t = (targetX - p->pos.x) / p->vel.x;
    if (t < 0) return p->pos.y;
    float lo = AT + p->r, hi = AB - p->r, span = hi - lo;
    float y = p->pos.y + p->vel.y * t - lo;
    float m = fmodf(fabsf(y), 2 * span);
    float folded = m > span ? 2 * span - m : m;
    return lo + folded;
}

static void HockeyAI(Player *s, float dt) {
    PadRaw *o = &s->in; memset(o, 0, sizeof(*o));
    int k = s->idx, df = s->ai.diff;
    float dir = k == 0 ? 1.0f : -1.0f;
    float ownX = k == 0 ? AL : AR, oppX = k == 0 ? AR : AL;
    float speedK[3] = { 0.5f, 0.8f, 1.0f };
    float R = StrikerR(k);
    // most urgent puck: closest to my goal weighted by approach speed
    Puck *tp = NULL; float best = 1e9f;
    for (int i = 0; i < HK_MAX_PUCKS; i++) {
        Puck *p = &HK.pk[i];
        if (!p->active) continue;
        float distGoal = fabsf(p->pos.x - ownX);
        float approach = -p->vel.x * dir;   // positive when heading to my goal
        float sc = distGoal - approach * 0.3f;
        if (sc < best) { best = sc; tp = p; }
    }
    Vector2 target = k == 0 ? V2(AL + 160, ACY) : V2(AR - 160, ACY);
    bool attack = false;
    s->ai.reactT -= dt;
    if (tp) {
        float reach = R + tp->r - 12;   // strikers can touch pucks that overlap the halfway line
        bool inMyHalf = k == 0 ? tp->pos.x < ACX + reach : tp->pos.x > ACX - reach;
        bool comingFast = (-tp->vel.x * dir) > 500;
        if (inMyHalf && !(comingFast && fabsf(tp->pos.x - ownX) > 380)) {
            HK.aiReTarget[k] -= dt;
            if (HK.aiReTarget[k] <= 0) { HK.aimOff[k] = frange(-110, 110); HK.aiReTarget[k] = frange(0.8f, 2.0f); }
            Vector2 goal = V2(oppX, ACY + HK.aimOff[k] * (df == 0 ? 0 : 1));
            Vector2 toGoal = Vector2Normalize(Vector2Subtract(goal, tp->pos));
            Vector2 behind = Vector2Subtract(tp->pos, Vector2Scale(toGoal, tp->r + R + 14));
            Vector2 meToPuck = Vector2Subtract(tp->pos, s->pos);
            float d = Vector2Length(meToPuck);
            bool lined = d > 1 && Vector2DotProduct(Vector2Scale(meToPuck, 1 / d), toGoal) > 0.75f;
            if (lined && d < R + tp->r + 140) {
                target = Vector2Add(tp->pos, Vector2Scale(toGoal, 80)); attack = true;
                if (df >= 1 && s->dashCD <= 0 && d < R + tp->r + 70 && frand() < (df == 2 ? 0.25f : 0.08f)) o->btn[BTN_A] = true;
            } else {
                // circle round so we don't knock it into our own goal
                if (Vector2DotProduct(Vector2Subtract(s->pos, tp->pos), toGoal) > 0) behind = Vector2Add(behind, V2(-dir * 40, (s->pos.y < tp->pos.y ? -1 : 1) * (R + tp->r + 30)));
                target = behind;
            }
        } else {
            float lineX = ownX + dir * (df == 2 ? 190 : 150);
            float py = HockeyPredictY(tp, lineX);
            float follow = df == 0 ? 0.45f : (df == 1 ? 0.8f : 1.0f);
            float gh = GoalHalf(k == 0 ? 0 : 1);
            target = V2(lineX, Clamp(ACY + (py - ACY) * follow, ACY - gh - 20, ACY + gh + 20));
        }
    }
    Vector2 to = Vector2Subtract(target, s->pos);
    float d = Vector2Length(to);
    Vector2 mv = d > 1 ? Vector2Scale(to, fminf(1.0f, d / (attack ? 40.0f : 90.0f)) / d) : V2(0, 0);
    mv = Vector2Scale(mv, speedK[df]);
    // reaction lag on easy/normal
    float lag = df == 0 ? 6 : (df == 1 ? 12 : 30);
    s->ai.moveDir = Vector2Add(s->ai.moveDir, Vector2Scale(Vector2Subtract(mv, s->ai.moveDir), 1 - expf(-lag * dt)));
    o->move = s->ai.moveDir;
}

static void HockeyPowerUps(float dt) {
    if (!HK.powerups) return;
    for (int k = 0; k < 2; k++) { if (HK.bigT[k] > 0) HK.bigT[k] -= dt; if (HK.wideT[k] > 0) HK.wideT[k] -= dt; }
    if (HK.ghostT > 0) HK.ghostT -= dt;
    if (W.phase == PH_FIGHT) {
        HK.puTimer -= dt;
        if (HK.puTimer <= 0) {
            HK.puTimer = frange(7, 11);
            for (int i = 0; i < 3; i++) if (!HK.pu[i].active) {
                HK.pu[i].active = true; HK.pu[i].type = rand() % HKP_COUNT; HK.pu[i].t = 0; HK.pu[i].life = 10;
                HK.pu[i].pos = V2(frange(ACX - 420, ACX + 420), frange(AT + 120, AB - 120));
                AddRing(HK.pu[i].pos, 120, 0.5f, 5, HKP_COL[HK.pu[i].type]); PlaySfx(SFX_SPAWN, 0.35f, 1.4f);
                break;
            }
        }
    }
    for (int i = 0; i < 3; i++) {
        if (!HK.pu[i].active) continue;
        HK.pu[i].t += dt; HK.pu[i].life -= dt;
        if (HK.pu[i].life <= 0) { HK.pu[i].active = false; continue; }
        int who = -1;
        for (int k = 0; k < 2; k++) if (Vector2Distance(W.pl[k].pos, HK.pu[i].pos) < StrikerR(k) + 28) who = k;
        for (int j = 0; j < HK_MAX_PUCKS && who < 0; j++) {
            Puck *p = &HK.pk[j];
            if (p->active && p->lastTouch >= 0 && Vector2Distance(p->pos, HK.pu[i].pos) < p->r + 28) who = p->lastTouch;
        }
        if (who < 0 || W.phase != PH_FIGHT) continue;   // no pickups during the goal celebration
        int t = HK.pu[i].type;
        HK.pu[i].active = false;
        switch (t) {
            case HKP_BIG: HK.bigT[who] = 10; break;
            case HKP_WIDE: HK.wideT[1 - who] = 10; break;   // opponent's goal opens up
            case HKP_GHOST: HK.ghostT = 6; break;
            case HKP_MULTI:
                for (int j = 0; j < HK_MAX_PUCKS; j++) if (!HK.pk[j].active && HK.pk[j].respawnT <= 0) {
                    HockeyPlacePuck(&HK.pk[j], HK.pu[i].pos); HK.pk[j].temp = true; HK.pk[j].vel = VAng(frange(0, 6.28f), 500); break;
                }
                break;
        }
        W.pl[who].pickups++;
        PlaySfx(SFX_POWERUP, 0.55f, 1);
        AddText(V2(HK.pu[i].pos.x, HK.pu[i].pos.y - 40), HKP_NAME[t], HKP_COL[t], 40, 1.4f);
        Burst(HK.pu[i].pos, 30, 100, 500, HKP_COL[t], 0.6f, PK_SPARK);
    }
}

static void HockeyStep(float dt, float realDt) {
    switch (W.phase) {
        case PH_COUNTDOWN: {
            int before = (int)(W.phaseT * 2); W.phaseT += realDt; int after = (int)(W.phaseT * 2);
            if (W.phaseT < realDt * 1.5f || (after != before && after < 3)) PlaySfx(SFX_BEEP, 0.5f, 1);
            if (W.phaseT >= 1.5f) { W.phase = PH_FIGHT; W.phaseT = 0; PlaySfx(SFX_GO, 0.6f, 1); GridForce(V2(ACX, ACY), 25, 800); }
        } break;
        case PH_ROUNDEND:
            W.phaseT += realDt;
            if (W.phaseT > 1.6f) W.camFocusW = Approach(W.camFocusW, 0, realDt * 1.5f);
            if (W.phaseT > (HK.score[W.lastWinner] >= HK.firstTo ? 3.0f : 1.8f)) {
                if (HK.score[W.lastWinner] >= HK.firstTo) {
                    W.phase = PH_MATCHEND; W.phaseT = 0; A.endSel = 0;
                    if (!W.attract) { HKS.matches++; if (W.lastWinner == 0) HKS.winsP1++; else HKS.winsP2++; SaveData(); }
                    PlaySfx(SFX_FANFARE, 0.7f, 1);
                } else { HockeyResetPositions(1 - W.lastWinner); W.phase = PH_COUNTDOWN; W.phaseT = 0.6f; }
            }
            break;
        case PH_MATCHEND:
            W.phaseT += realDt;
            if (W.attract && W.phaseT > 3.5f) { A.attractT = 999; }
            break;
    }
    for (int k = 0; k < 2; k++) {
        if (W.phase == PH_MATCHEND) break;
        if (W.pl[k].cpu) HockeyAI(&W.pl[k], dt);
        HockeyStrikerUpdate(&W.pl[k], dt);
    }
    if (W.phase == PH_FIGHT) {   // safety net: there must always be a puck on the table or on its way
        int live = 0;
        for (int i = 0; i < HK_MAX_PUCKS; i++) if (HK.pk[i].active || HK.pk[i].respawnT > 0) live++;
        if (live == 0) { HK.pk[0].respawnT = 1.0f; HK.pk[0].temp = false; }
    }
    if (W.phase == PH_FIGHT || W.phase == PH_ROUNDEND) {
        for (int i = 0; i < HK_MAX_PUCKS; i++) {
            Puck *p = &HK.pk[i];
            if (p->active && (p->pos.x < AL - 200 || p->pos.x > AR + 200 || p->pos.y < AT - 100 || p->pos.y > AB + 100 || isnan(p->pos.x) || isnan(p->pos.y))) {
                p->active = false; p->respawnT = p->temp ? 0 : 0.8f;   // escaped the table somehow: bring it back
            }
            if (!p->active) {
                if (p->respawnT > 0 && W.phase == PH_FIGHT) { p->respawnT -= dt; if (p->respawnT <= 0) { HockeyPlacePuck(p, V2(ACX, frange(ACY - 200, ACY + 200))); PlaySfx(SFX_SPAWN, 0.4f, 1.2f); } }
                continue;
            }
            p->age += dt;
            for (int sub = 0; sub < 5 && p->active; sub++) HockeyPuckStep(p, dt / 5);
            if (!p->active) continue;
            // stalled puck: an air puff from the table gets it moving again
            if (Vector2Length(p->vel) < 70 && W.phase == PH_FIGHT) {
                p->slowT += dt;
                if (p->slowT > 2.5f) {
                    p->slowT = 0;
                    p->vel = VAng(frange(0, 2 * PI), 650);
                    AddRing(p->pos, 140, 0.4f, 6, W.accent); GridForce(p->pos, 18, 200); PlaySfx(SFX_DASH, 0.4f, 0.8f);
                }
            } else p->slowT = 0;
            // puck vs puck
            for (int j = i + 1; j < HK_MAX_PUCKS; j++) {
                Puck *q = &HK.pk[j];
                if (!q->active) continue;
                Vector2 d = Vector2Subtract(q->pos, p->pos); float dl = Vector2Length(d);
                if (dl < p->r + q->r && dl > 0.01f) {
                    Vector2 n = Vector2Scale(d, 1 / dl); float ov = (p->r + q->r - dl) * 0.5f;
                    p->pos = Vector2Subtract(p->pos, Vector2Scale(n, ov)); q->pos = Vector2Add(q->pos, Vector2Scale(n, ov));
                    float rel = Vector2DotProduct(Vector2Subtract(q->vel, p->vel), n);
                    if (rel < 0) { p->vel = Vector2Add(p->vel, Vector2Scale(n, rel)); q->vel = Vector2Subtract(q->vel, Vector2Scale(n, rel)); PlaySfx(SFX_PUCK, 0.3f, 1.3f); }
                }
            }
            float sp = Vector2Length(p->vel);
            if (sp > 400 && frand() < sp / 2500) Emit(PK_DOT, p->pos, Vector2Scale(p->vel, -0.05f), 0.25f, 24, ColA(WHITE, 0.6f), 2);
            if (sp > 600) GridForceH(p->pos, sp / 900, 90, 0.2f);
            p->trailHead = (p->trailHead + 1) % HK_TRAIL; p->trail[p->trailHead] = p->pos;
            // match point drama: slow down a shot about to win it
            for (int side = 0; side < 2; side++) {
                int scorer = 1 - side;
                float gx = side == 0 ? AL : AR;
                if (HK.score[scorer] == HK.firstTo - 1 && !p->mpWarned && fabsf(p->pos.x - gx) < 280 && fabsf(p->pos.y - ACY) < GoalHalf(side) &&
                    (side == 0 ? p->vel.x < -700 : p->vel.x > 700)) { p->mpWarned = true; SlowMo(0.3f, 0.35f); }
            }
        }
    }
    HockeyPowerUps(dt);
    if (HK.well) GridForceH(V2(ACX, ACY), -2.0f - sinf(W.wellPulse * 4), 300, 0.04f);
}

//------------------------------------------------------------------ drawing
static void HockeyDraw(void) {
    Color gb = ColLerp(C_GRID, W.accent, 0.25f);
    GridDraw(gb, 0.8f);
    BeginBlendMode(BLEND_ADDITIVE);
    Color line = ColA(W.accent, 0.8f);
    // rails with gaps at the goals
    for (int side = 0; side < 2; side++) {
        float gx = side == 0 ? AL - 4 : AR + 4, gh = GoalHalf(side);
        Color gc = W.pl[side].col;
        QLine(V2(gx, AT - 4), V2(gx, ACY - gh), 4, line); QLine(V2(gx, ACY + gh), V2(gx, AB + 4), 4, line);
        QLine(V2(gx, AT - 4), V2(gx, ACY - gh), 12, ColA(W.accent, 0.15f)); QLine(V2(gx, ACY + gh), V2(gx, AB + 4), 12, ColA(W.accent, 0.15f));
        // goal mouth
        float pulse = 0.6f + 0.4f * sinf(A.t * 5 + side);
        QLine(V2(gx, ACY - gh), V2(gx, ACY + gh), 6, ColA(gc, 0.5f * pulse));
        Glow(V2(gx, ACY), gh * 2.6f, ColA(gc, 0.18f));
        for (int s = -1; s <= 1; s += 2) { Glow(V2(gx, ACY + s * gh), 50, ColA(WHITE, 0.7f)); NeonCircle(V2(gx, ACY + s * gh), 10, WHITE, 1, 12); }
        // crease
        Vector2 prev = V2(gx, ACY - 220);
        for (int s = 1; s <= 16; s++) {
            float a = -PI / 2 + s * PI / 16;
            Vector2 q = V2(gx + (side == 0 ? 1 : -1) * cosf(a) * 220, ACY + sinf(a) * 220);
            QLine(prev, q, 2.5f, ColA(gc, 0.45f)); prev = q;
        }
    }
    QLine(V2(AL - 4, AT - 4), V2(AR + 4, AT - 4), 4, line); QLine(V2(AL - 4, AB + 4), V2(AR + 4, AB + 4), 4, line);
    QLine(V2(AL - 4, AT - 4), V2(AR + 4, AT - 4), 12, ColA(W.accent, 0.15f)); QLine(V2(AL - 4, AB + 4), V2(AR + 4, AB + 4), 12, ColA(W.accent, 0.15f));
    for (float y = AT; y < AB; y += 40) QLine(V2(ACX, y), V2(ACX, fminf(y + 22, AB)), 3, ColA(W.accent, 0.5f));
    NeonCircle(V2(ACX, ACY), 150, W.accent, 0.5f, 40);
    if (HK.well) {
        Glow(V2(ACX, ACY), 380 + sinf(W.wellPulse * 4) * 30, ColA(ARENA_COL[3], 0.35f));
        for (int i = 0; i < 3; i++) { float r = 30 + fmodf(W.wellPulse * 50 + i * 40, 120); NeonCircle(V2(ACX, ACY), r, ARENA_COL[3], 0.5f * (1 - (r - 30) / 120), 32); }
    }
    for (int i = 0; i < 3; i++) if (HK.pu[i].active) {
        Color c = HKP_COL[HK.pu[i].type];
        float blink = HK.pu[i].life < 3 ? (fmodf(HK.pu[i].life * 6, 1) < 0.5f ? 0.3f : 1) : 1;
        Vector2 hex[6]; for (int k = 0; k < 6; k++) hex[k] = VAng(k * PI / 3, 28);
        Glow(HK.pu[i].pos, 130, ColA(c, 0.35f * blink));
        NeonPoly(hex, 6, HK.pu[i].pos, HK.pu[i].t * 1.5f, 1, c, blink);
    }
    FxDraw();
    // pucks
    for (int i = 0; i < HK_MAX_PUCKS; i++) {
        Puck *p = &HK.pk[i];
        if (!p->active) continue;
        float vis = HK.ghostT > 0 ? (0.15f + 0.85f * (fmodf(A.t * 3 + i * 0.3f, 1) < 0.18f ? 1 : 0)) : 1;
        Color pc = p->temp ? HKP_COL[HKP_MULTI] : (p->lastTouch >= 0 ? ColLerp(WHITE, W.pl[p->lastTouch].col, 0.35f) : WHITE);
        for (int t = 0; t < HK_TRAIL - 1; t++) {
            int a = (p->trailHead - t + HK_TRAIL) % HK_TRAIL, b = (p->trailHead - t - 1 + HK_TRAIL) % HK_TRAIL;
            float k = 1 - (float)t / HK_TRAIL;
            QLine(p->trail[a], p->trail[b], p->r * 1.4f * k, ColA(pc, 0.25f * k * vis));
        }
        Glow(p->pos, p->r * 6, ColA(pc, 0.45f * vis));
        QDisc(p->pos, p->r, ColA(pc, 0.35f * vis), 20);
        NeonCircle(p->pos, p->r, pc, vis, 24);
        NeonCircle(p->pos, p->r * 0.55f, pc, 0.6f * vis, 16);
    }
    // strikers
    for (int k = 0; k < 2; k++) {
        Player *s = &W.pl[k];
        float R = StrikerR(k);
        for (int i = 0; i < TRAIL_LEN - 1; i++) {
            int a = (s->trailHead - i + TRAIL_LEN) % TRAIL_LEN, b = (s->trailHead - i - 1 + TRAIL_LEN) % TRAIL_LEN;
            float kk = 1 - (float)i / TRAIL_LEN;
            QLine(s->trail[a], s->trail[b], R * 0.8f * kk, ColA(s->col, 0.15f * kk));
        }
        Glow(s->pos, R * 4.5f, ColA(s->col, 0.4f));
        QDisc(s->pos, R, ColA(s->col, 0.12f), 24);
        NeonCircle(s->pos, R, ColLerp(s->col, WHITE, s->dashT > 0 ? 0.6f : 0), 1, 32);
        NeonCircle(s->pos, R * 0.62f, s->col, 0.8f, 24);
        Glow(s->pos, R * 0.9f, ColA(WHITE, 0.6f));
        if (s->dashCD <= 0) NeonCircle(s->pos, R + 8, ColA(s->col, 0.6f), 0.4f, 32);
        if (HK.bigT[k] > 0) NeonCircle(s->pos, R + 14 + sinf(A.t * 8) * 3, HKP_COL[HKP_BIG], 0.6f, 32);
    }
    EndBlendMode();
    for (int i = 0; i < 3; i++) if (HK.pu[i].active) TxtC(fUI, HKP_LETTER[HK.pu[i].type], HK.pu[i].pos.x, HK.pu[i].pos.y + 2, 34, WHITE);
    FxDrawTexts();
}

static void HockeyHud(void) {
    char buf[48];
    for (int k = 0; k < 2; k++) {
        Player *p = &W.pl[k];
        snprintf(buf, sizeof(buf), "%s%s", k == 0 ? "CYAN" : "MAGENTA", p->cpu ? "  CPU" : "");
        Txt(fUI, buf, k == 0 ? 60 : VW - 60, 40, 40, p->col, k == 0 ? 0 : 2);
        const char *tags[3] = { 0 }; int nt = 0;
        if (HK.bigT[k] > 0) tags[nt++] = "BIG STRIKER";
        if (HK.wideT[1 - k] > 0) tags[nt++] = "WIDE GOAL";
        for (int t = 0; t < nt; t++) Txt(fUI, tags[t], k == 0 ? 60 + t * 220 : VW - 60 - t * 220, 86, 28, k == 0 ? HKP_COL[t == 0 && HK.bigT[k] > 0 ? HKP_BIG : HKP_WIDE] : HKP_COL[t == 0 && HK.bigT[k] > 0 ? HKP_BIG : HKP_WIDE], k == 0 ? 0 : 2);
    }
    snprintf(buf, sizeof(buf), "%d", HK.score[0]); Txt(fBig, buf, VW / 2 - 40, 56, 96, C_P1, 2);
    snprintf(buf, sizeof(buf), "%d", HK.score[1]); Txt(fBig, buf, VW / 2 + 40, 56, 96, C_P2, 0);
    TxtC(fBig, ":", VW / 2, 52, 80, C_DIM);
    snprintf(buf, sizeof(buf), W.attract ? "DEMO" : "FIRST TO %d", HK.firstTo); TxtC(fUI, buf, VW / 2, 102, 24, C_DIM);
}

static void HockeyOverlay(void) {
    if (W.phase == PH_COUNTDOWN) {
        float f = fmodf(W.phaseT * 2, 1);
        BigCenter(W.phaseT < 1.0f ? "READY" : "GO", ACY, 130, WHITE, 1.3f - f * 0.3f, 1 - f * 0.5f);
    } else if (W.phase == PH_FIGHT && W.phaseT < 0.01f) {
    } else if (W.phase == PH_ROUNDEND && W.phaseT > 0.25f) {
        float a = Clamp((W.phaseT - 0.25f) * 3, 0, 1);
        Player *w = &W.pl[W.lastWinner];
        TxtC(fTitle, "GOAL!", VW / 2, ACY - 60, 140, ColA(ColLerp(w->col, WHITE, 0.3f), a));
        char buf[32]; snprintf(buf, sizeof(buf), "%d  -  %d", HK.score[0], HK.score[1]);
        TxtC(fBig, buf, VW / 2, ACY + 70, 90, ColA(WHITE, a));
    }
}
