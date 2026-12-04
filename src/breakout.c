// NEON CLASH - Breakout: solo or co-op paddles, generated levels, brick types, power-ups, CPU partner

#define BO_COLS 15
#define BO_ROWS 11
#define BO_BW 112.0f
#define BO_BH 38.0f
#define BO_GAP 6.0f
#define BO_MAX_BALLS 12
#define BO_BALL_R 11.0f
#define BO_PAD_Y (AB - 46)
#define BO_PAD_H 20.0f
#define BO_PAD_HW 110.0f
#define BO_BALL_TRAIL 12

enum { BR_NORMAL, BR_TOUGH, BR_EXPLOSIVE, BR_STEEL };
enum { BC_MULTI, BC_WIDE, BC_LASER, BC_SLOW, BC_FIRE, BC_CATCH, BC_LIFE, BC_SHRINK, BC_COUNT };
static const char *BC_LETTER[BC_COUNT] = { "M", "W", "L", "S", "F", "C", "+", "-" };
static const char *BC_NAME[BC_COUNT] = { "MULTIBALL", "WIDE PADDLE", "LASERS", "SLOW BALL", "FIREBALL", "CATCH", "EXTRA LIFE", "SHRINK" };
static const Color BC_COL[BC_COUNT] = {
    { 255, 240, 60, 255 }, { 90, 160, 255, 255 }, { 255, 70, 70, 255 }, { 120, 255, 255, 255 },
    { 255, 140, 30, 255 }, { 70, 255, 140, 255 }, { 255, 255, 255, 255 }, { 160, 60, 255, 255 } };

typedef struct { bool alive; int type, hp, maxHp, fuseOwner; float hitFlash, fuse, appear; Color col; } Brick;
typedef struct {
    bool active; Vector2 pos, vel; float spin; int stuck; float stuckOff, stuckT; int lastPad;
    Vector2 trail[BO_BALL_TRAIL]; int trailHead;
} Ball;
typedef struct { bool active; Vector2 pos; int type; float t; } Capsule;
typedef struct { bool active; Vector2 pos; int owner; } Laser;

typedef struct {
    Brick br[BO_ROWS][BO_COLS];
    float rowOff[BO_ROWS], rowAmp[BO_ROWS], rowFreq[BO_ROWS];
    Ball ball[BO_MAX_BALLS];
    Capsule cap[10];
    Laser las[32];
    int level, lives, combo, bestCombo, players;
    long score, nextLife;
    float padX[2], padV[2], padFlash[2], padDashT[2], padDashCD[2];
    float wideT[2], laserT[2], catchT[2], shrinkT[2], laserCD[2];
    float slowT, fireT, levelTime, speedBoost;
    float aiLaunch[2];
    int bricksLeft;
    bool newHi;
} Breakout;
static Breakout BO;

static float FieldX0(void) { return ACX - (BO_COLS * (BO_BW + BO_GAP) - BO_GAP) / 2; }
static Rectangle BrickRect(int r, int c) {
    return (Rectangle){ FieldX0() + c * (BO_BW + BO_GAP) + BO.rowOff[r], AT + 70 + r * (BO_BH + BO_GAP), BO_BW, BO_BH };
}
static float PadHW(int k) { return BO_PAD_HW * (BO.wideT[k] > 0 ? 1.55f : 1.0f) * (BO.shrinkT[k] > 0 ? 0.65f : 1.0f); }
static float BallSpeed(void) { return (fminf(640 + BO.level * 22, 880) + BO.speedBoost) * (BO.slowT > 0 ? 0.65f : 1.0f); }

static Color RowColor(int r) {
    static const Color rc[6] = { { 255, 50, 120, 255 }, { 255, 140, 30, 255 }, { 255, 230, 60, 255 },
                                 { 60, 255, 140, 255 }, { 0, 220, 255, 255 }, { 170, 90, 255, 255 } };
    return rc[r % 6];
}

//------------------------------------------------------------------ level generation
static const char *INVADER[8] = { "..X.....X..", "...X...X...", "..XXXXXXX..", ".XX.XXX.XX.", "XXXXXXXXXXX", "X.XXXXXXX.X", "X.X.....X.X", "...XX.XX..." };

static void SetBrick(int r, int c, int type, int hp) {
    if (r < 0 || r >= BO_ROWS || c < 0 || c >= BO_COLS) return;
    Brick *b = &BO.br[r][c];
    b->alive = true; b->type = type; b->hp = b->maxHp = hp; b->hitFlash = 0; b->fuse = 0;
    b->appear = -(r * 0.05f + c * 0.015f);
    b->col = type == BR_STEEL ? (Color){ 150, 170, 210, 255 } : (type == BR_EXPLOSIVE ? (Color){ 255, 60, 30, 255 } : RowColor(r));
}

static void BuildLevel(int n) {
    memset(BO.br, 0, sizeof(BO.br));
    for (int r = 0; r < BO_ROWS; r++) { BO.rowOff[r] = 0; BO.rowAmp[r] = 0; BO.rowFreq[r] = 0; }
    int rows = n == 1 ? 5 : (int)fminf(6 + n / 2, BO_ROWS);
    int pat = n == 1 ? 0 : (n - 2) % 8;
    float tough = fminf(0.08f + n * 0.04f, 0.5f), explode = fminf(0.04f + n * 0.008f, 0.1f), steel = n >= 4 ? fminf(0.02f + n * 0.005f, 0.08f) : 0;
    int hpT = n >= 7 ? 3 : 2;
    unsigned int seed = (unsigned)(n * 7919 + 17);
    #define RNDF() ((seed = seed * 1103515245u + 12345u), ((seed >> 8) & 0xFFFF) / 65535.0f)
    for (int r = 0; r < rows; r++) for (int c = 0; c < BO_COLS; c++) {
        bool on = false;
        int mc = c < BO_COLS / 2 ? c : BO_COLS - 1 - c;   // mirrored column for symmetric patterns
        switch (pat) {
            case 0: on = true; break;
            case 1: on = mc + r >= rows - 2; break;                                                             // pyramid
            case 2: on = ((r + c) & 1) == 0 || r == 0; break;                                                   // checker
            case 3: { int cr = rows / 2; on = abs(r - cr) + abs(c - BO_COLS / 2) <= 6; } break;                 // diamond
            case 4: on = true; break;                                                                           // stripes (steel rows below)
            case 5: { int ir = r - (rows - 8) / 2, ic = c - 2; on = ir >= 0 && ir < 8 && ic >= 0 && ic < 11 && INVADER[ir][ic] == 'X'; } break;
            case 6: on = (mc <= 2) || (r <= 1) || (r == rows - 1 && mc >= 5); break;                             // towers and bridge
            case 7: { float v = RNDF(); on = v < 0.65f; } break;                                                 // noise (mirrored below)
        }
        if (pat == 7 && c > BO_COLS / 2) on = BO.br[r][BO_COLS - 1 - c].alive;
        if (!on) continue;
        float roll = RNDF();
        int type = BR_NORMAL, hp = 1;
        if (pat == 4 && r % 3 == 2 && c % 3 == 0) { type = BR_STEEL; hp = 1; }
        else if (roll < steel && n > 3) type = BR_STEEL;
        else if (roll < steel + explode) type = BR_EXPLOSIVE;
        else if (roll < steel + explode + tough) { type = BR_TOUGH; hp = hpT; }
        if (n == 1 && (c == 4 || c == 10) && r == 2) type = BR_EXPLOSIVE;
        SetBrick(r, c, type, hp);
    }
    // keep symmetric noise patterns' types mirrored too
    if (pat == 7) for (int r = 0; r < rows; r++) for (int c = BO_COLS / 2 + 1; c < BO_COLS; c++) {
        Brick *m = &BO.br[r][BO_COLS - 1 - c];
        if (m->alive) { BO.br[r][c] = *m; }
    }
    // sliding rows on later levels: thin them out so they have room to move
    if (n >= 5) {
        int movers = n >= 9 ? 2 : 1;
        for (int m = 0; m < movers; m++) {
            int r = 1 + (m * 3 + n) % (rows - 1);
            for (int c = 0; c < BO_COLS; c++) if (c < 2 || c > BO_COLS - 3 || (c % 2)) BO.br[r][c].alive = false;
            BO.rowAmp[r] = 220; BO.rowFreq[r] = 0.18f + 0.04f * m;
        }
    }
    BO.bricksLeft = 0;
    for (int r = 0; r < BO_ROWS; r++) for (int c = 0; c < BO_COLS; c++) if (BO.br[r][c].alive && BO.br[r][c].type != BR_STEEL) BO.bricksLeft++;
    #undef RNDF
}

//------------------------------------------------------------------ balls
static Ball *NewBall(void) {
    for (int i = 0; i < BO_MAX_BALLS; i++) if (!BO.ball[i].active) { memset(&BO.ball[i], 0, sizeof(Ball)); BO.ball[i].active = true; BO.ball[i].stuck = -1; return &BO.ball[i]; }
    return NULL;
}

static void StickBall(int pad) {
    Ball *b = NewBall();
    if (!b) return;
    b->stuck = pad; b->stuckOff = frange(-30, 30); b->stuckT = 0; b->lastPad = pad;
    b->pos = V2(BO.padX[pad] + b->stuckOff, BO_PAD_Y - BO_PAD_H / 2 - BO_BALL_R - 1);
    for (int i = 0; i < BO_BALL_TRAIL; i++) b->trail[i] = b->pos;
    BO.aiLaunch[pad] = frange(0.5f, 1.0f);
}

static int CountBalls(void) { int n = 0; for (int i = 0; i < BO_MAX_BALLS; i++) if (BO.ball[i].active) n++; return n; }

static void LaunchBall(Ball *b) {
    int k = b->stuck; if (k < 0) return;
    float off = Clamp(b->stuckOff / PadHW(k), -1, 1);
    float ang = -PI / 2 + off * 0.9f + Clamp(BO.padV[k] / 3000, -0.3f, 0.3f);
    b->vel = VAng(ang, BallSpeed());
    b->stuck = -1;
    PlaySfx(SFX_PADDLE, 0.5f, 1.3f);
}

static void BreakoutAddScore(long pts, Vector2 at, Color c, bool show, int owner) {
    BO.score += pts;
    CreditScore(owner, pts);
    if (show) { char buf[16]; snprintf(buf, sizeof(buf), "%ld", pts); AddText(at, buf, c, 28, 0.7f); }
    if (BO.score >= BO.nextLife) {
        BO.lives++; BO.nextLife += 50000;
        AddText(V2(ACX, ACY), "EXTRA LIFE", C_GREEN, 60, 1.8f); PlaySfx(SFX_LIFE, 0.7f, 1);
    }
}

static void DropCapsule(Vector2 pos) {
    for (int i = 0; i < 10; i++) if (!BO.cap[i].active) {
        float r = frand();
        int t = r < 0.04f ? BC_LIFE : (r < 0.12f ? BC_SHRINK : rand() % 6);
        BO.cap[i] = (Capsule){ true, pos, t, 0 };
        return;
    }
}

static void DestroyBrick(int r, int c, int owner) {
    Brick *b = &BO.br[r][c];
    if (!b->alive) return;
    b->alive = false;
    Rectangle rc = BrickRect(r, c);
    Vector2 ctr = V2(rc.x + rc.width / 2, rc.y + rc.height / 2);
    if (b->type != BR_STEEL) BO.bricksLeft--;
    BO.combo++; if (BO.combo > BO.bestCombo) BO.bestCombo = BO.combo;
    int mult = 1 + BO.combo / 5; if (mult > 8) mult = 8;
    long pts = (b->type == BR_TOUGH ? 100 : (b->type == BR_EXPLOSIVE ? 120 : 50)) * mult;
    BreakoutAddScore(pts, ctr, ColLerp(b->col, WHITE, 0.4f), mult > 1, owner);
    Burst(ctr, 18, 100, 500, b->col, 0.6f, PK_SPARK);
    for (int i = 0; i < 4; i++) Emit(PK_SHARD, ctr, VAng(frange(0, 6.28f), frange(100, 400)), frange(0.5f, 1.0f), frange(14, 30), b->col, 1.5f);
    Emit(PK_DOT, ctr, V2(0, 0), 0.2f, 120, ColLerp(b->col, WHITE, 0.5f), 0);
    GridForce(ctr, 10, 140);
    static const int penta[5] = { 0, 3, 5, 7, 10 };
    float pitch = powf(2.0f, (penta[BO.combo % 5] + 12 * ((BO.combo / 5) % 3)) / 12.0f) * 0.8f;
    PlaySfx(SFX_BRICK, 0.4f, Clamp(pitch, 0.6f, 3.0f));
    if (BO.combo > 1 && BO.combo % 10 == 0) {
        char buf[24]; snprintf(buf, sizeof(buf), "COMBO x%d", mult);
        AddText(V2(ACX, BO_PAD_Y - 160), buf, C_GOLD, 52, 1.2f);
    }
    if (b->type == BR_EXPLOSIVE) {
        Explosion(ctr, b->col, 0.8f); AddShock(ctr, 0.6f, 0.6f); AddRing(ctr, 220, 0.5f, 10, b->col);
        Kick(0.3f, 0.03f, 0.008f); PlaySfx(SFX_EXPLODE, 0.6f, 1.1f);
        for (int dr = -1; dr <= 1; dr++) for (int dc = -1; dc <= 1; dc++) {
            int rr = r + dr, cc = c + dc;
            if (rr < 0 || cc < 0 || rr >= BO_ROWS || cc >= BO_COLS) continue;
            Brick *nb = &BO.br[rr][cc];
            if (nb->alive && nb->type != BR_STEEL && nb->fuse <= 0) { nb->fuse = 0.09f; nb->fuseOwner = owner; }
        }
    } else if (frand() < 0.13f) DropCapsule(ctr);
}

static void HitBrick(int r, int c, bool fire, int owner) {
    Brick *b = &BO.br[r][c];
    if (b->type == BR_STEEL) { b->hitFlash = 1; PlaySfx(SFX_STEEL, 0.4f, frange(0.95f, 1.05f)); return; }
    b->hp -= fire ? 99 : 1; b->hitFlash = 1;
    if (b->hp <= 0) DestroyBrick(r, c, owner);
    else { PlaySfx(SFX_STEEL, 0.3f, 1.5f); Rectangle rc = BrickRect(r, c); Burst(V2(rc.x + rc.width / 2, rc.y + rc.height / 2), 6, 60, 250, b->col, 0.3f, PK_SPARK); }
}

static bool BallBricks(Ball *b) {
    float y0 = AT + 70;
    int r0 = (int)((b->pos.y - BO_BALL_R - y0) / (BO_BH + BO_GAP)) - 1, r1 = (int)((b->pos.y + BO_BALL_R - y0) / (BO_BH + BO_GAP)) + 1;
    if (r1 < 0 || r0 >= BO_ROWS) return false;
    if (r0 < 0) r0 = 0; if (r1 >= BO_ROWS) r1 = BO_ROWS - 1;
    bool fire = BO.fireT > 0;
    for (int r = r0; r <= r1; r++) for (int c = 0; c < BO_COLS; c++) {
        Brick *br = &BO.br[r][c];
        if (!br->alive || br->appear < 0) continue;
        Rectangle rc = BrickRect(r, c);
        if (b->pos.x < rc.x - BO_BALL_R || b->pos.x > rc.x + rc.width + BO_BALL_R) continue;
        Vector2 push, n;
        if (!CircleRect(b->pos, BO_BALL_R, rc, &push, &n)) continue;
        if (fire && br->type != BR_STEEL) { HitBrick(r, c, true, b->lastPad); continue; }
        b->pos = Vector2Add(b->pos, push);
        float vn = Vector2DotProduct(b->vel, n);
        if (vn < 0) b->vel = Vector2Subtract(b->vel, Vector2Scale(n, 2 * vn));
        HitBrick(r, c, false, b->lastPad);
        return true;
    }
    return false;
}

static void BallStep(Ball *b, float dt) {
    float sp = Vector2Length(b->vel);
    // spin curves the ball sideways for a moment after a moving-paddle hit
    if (fabsf(b->spin) > 0.01f) { b->vel.x += b->spin * 700 * dt; b->spin *= expf(-1.6f * dt); }
    float want = BallSpeed();
    if (sp > 1) b->vel = Vector2Scale(b->vel, (sp + (want - sp) * fminf(1, dt * 2)) / sp);
    // never let it go too flat
    if (fabsf(b->vel.y) < want * 0.28f) { b->vel.y = (b->vel.y < 0 ? -1 : 1) * want * 0.28f; b->vel = Vector2Scale(Vector2Normalize(b->vel), want); }
    b->pos = Vector2Add(b->pos, Vector2Scale(b->vel, dt));
    if (b->pos.x < AL + BO_BALL_R) { b->pos.x = AL + BO_BALL_R; if (b->vel.x < 0) { b->vel.x = -b->vel.x; b->spin *= -0.5f; PlaySfx(SFX_BOUNCE, 0.2f, 1); GridForce(b->pos, 5, 90); } }
    if (b->pos.x > AR - BO_BALL_R) { b->pos.x = AR - BO_BALL_R; if (b->vel.x > 0) { b->vel.x = -b->vel.x; b->spin *= -0.5f; PlaySfx(SFX_BOUNCE, 0.2f, 1); GridForce(b->pos, 5, 90); } }
    if (b->pos.y < AT + BO_BALL_R) { b->pos.y = AT + BO_BALL_R; if (b->vel.y < 0) { b->vel.y = -b->vel.y; PlaySfx(SFX_BOUNCE, 0.2f, 1); GridForce(b->pos, 5, 90); } }
    BallBricks(b);
    // paddles
    if (b->vel.y > 0) {
        for (int k = 0; k < 2; k++) {
            if (!W.pl[k].active) continue;
            float hw = PadHW(k);
            Rectangle pr = { BO.padX[k] - hw, BO_PAD_Y - BO_PAD_H / 2, hw * 2, BO_PAD_H };
            Vector2 push, n;
            if (!CircleRect(b->pos, BO_BALL_R, pr, &push, &n)) continue;
            if (b->pos.y > BO_PAD_Y + 4) continue;   // already past the paddle face
            float off = Clamp((b->pos.x - BO.padX[k]) / hw, -1, 1);
            float ang = -PI / 2 + off * 1.1f;
            float s = BallSpeed();
            b->vel = VAng(ang, s);
            b->vel.x += Clamp(BO.padV[k] * 0.18f, -260, 260);
            b->vel = Vector2Scale(Vector2Normalize(b->vel), s);
            b->spin = Clamp(BO.padV[k] / 1600, -1, 1) * 0.9f;
            b->pos.y = pr.y - BO_BALL_R - 0.5f;
            b->lastPad = k;
            BO.combo = 0;
            BO.speedBoost = fminf(BO.speedBoost + 5, 260);
            BO.padFlash[k] = 1;
            PlaySfx(SFX_PADDLE, 0.5f, 1.0f + fabsf(off) * 0.3f);
            Burst(V2(b->pos.x, pr.y), 10, 100, 350, W.pl[k].col, 0.35f, PK_SPARK);
            GridForce(V2(b->pos.x, pr.y), 10, 160);
            Rumble(W.pl[k].dev, 0.15f, 0.3f, 60);
            if (BO.catchT[k] > 0) { b->stuck = k; b->stuckOff = b->pos.x - BO.padX[k]; b->stuckT = 0; b->vel = V2(0, 0); }
            break;
        }
    }
}

//------------------------------------------------------------------ paddles and CPU
static float PredictLandingX(Ball *b) {
    if (b->vel.y <= 1) return b->pos.x;
    float t = (BO_PAD_Y - BO_PAD_H / 2 - BO_BALL_R - b->pos.y) / b->vel.y;
    if (t < 0) return b->pos.x;
    float lo = AL + BO_BALL_R, hi = AR - BO_BALL_R, span = hi - lo;
    float x = b->pos.x + b->vel.x * t - lo;
    float m = fmodf(fabsf(x), 2 * span);
    return lo + (m > span ? 2 * span - m : m);
}

static void BreakoutAI(Player *p, float dt) {
    PadRaw *o = &p->in; memset(o, 0, sizeof(*o));
    int k = p->idx;
    bool two = W.pl[1 - k].active;
    float myHome = two ? (k == 0 ? ACX - 420 : ACX + 420) : ACX;
    float target = myHome;
    // most urgent ball heading down
    Ball *tb = NULL; float bestT = 1e9f;
    for (int i = 0; i < BO_MAX_BALLS; i++) {
        Ball *b = &BO.ball[i];
        if (!b->active || b->stuck >= 0 || b->vel.y <= 0) continue;
        float t = (BO_PAD_Y - b->pos.y) / b->vel.y;
        float lx = PredictLandingX(b);
        // partner covers its own side when both are present
        if (two) {
            float other = BO.padX[1 - k];
            if (fabsf(lx - other) + 60 < fabsf(lx - BO.padX[k]) && fabsf(lx - other) < PadHW(1 - k) + 200 && W.pl[1 - k].cpu == false && t > 0.25f) continue;
            if (W.pl[1 - k].cpu && ((k == 0) != (lx < ACX)) && fabsf(lx - other) < 500) continue;
        }
        if (t < bestT) { bestT = t; tb = b; }
    }
    if (tb) {
        float lx = PredictLandingX(tb);
        // aim: hit with the paddle edge towards the side with more bricks
        int leftCount = 0, rightCount = 0;
        for (int r = 0; r < BO_ROWS; r++) for (int c = 0; c < BO_COLS; c++) if (BO.br[r][c].alive && BO.br[r][c].type != BR_STEEL) { if (c < BO_COLS / 2) leftCount++; else rightCount++; }
        float aim = (leftCount > rightCount ? 1 : -1) * PadHW(k) * 0.35f;
        target = lx + (bestT < 0.6f ? aim : 0);
    } else {
        // chase good capsules
        float bd = 1e9f;
        for (int i = 0; i < 10; i++) {
            Capsule *c = &BO.cap[i];
            if (!c->active || c->type == BC_SHRINK) continue;
            float d = fabsf(c->pos.x - BO.padX[k]);
            if (d < bd && c->pos.y > AT + 300) { bd = d; target = c->pos.x; }
        }
    }
    float diff = target - BO.padX[k];
    o->move.x = Clamp(diff / 60, -1, 1);
    // launch stuck balls after a beat
    for (int i = 0; i < BO_MAX_BALLS; i++) if (BO.ball[i].active && BO.ball[i].stuck == k) {
        BO.aiLaunch[k] -= dt;
        if (BO.aiLaunch[k] <= 0) o->btn[BTN_A] = true;
    }
    if (BO.laserT[k] > 0) o->btn[BTN_RT] = true;
}

static void PaddleUpdate(int k, float dt) {
    Player *p = &W.pl[k];
    PadRaw *in = &p->in, *pv = &p->inPrev;
    float hw = PadHW(k);
    BO.padDashCD[k] -= dt; BO.padFlash[k] = Approach(BO.padFlash[k], 0, dt * 5);
    bool aPress = in->btn[BTN_A] && !pv->btn[BTN_A];
    bool hasStuck = false;
    for (int i = 0; i < BO_MAX_BALLS; i++) if (BO.ball[i].active && BO.ball[i].stuck == k) hasStuck = true;
    if (aPress && hasStuck && W.phase == PH_FIGHT) {
        for (int i = 0; i < BO_MAX_BALLS; i++) if (BO.ball[i].active && BO.ball[i].stuck == k) LaunchBall(&BO.ball[i]);
    } else {
        bool dashPress = (aPress) || (in->btn[BTN_LB] && !pv->btn[BTN_LB]) || (in->btn[BTN_LT] && !pv->btn[BTN_LT]);
        if (dashPress && BO.padDashCD[k] <= 0 && fabsf(in->move.x) > 0.2f) {
            BO.padDashT[k] = 0.1f; BO.padDashCD[k] = 0.7f; BO.padV[k] = (in->move.x > 0 ? 1 : -1) * 2800;
            PlaySfx(SFX_DASH, 0.4f, 1.2f); p->dashes++;
        }
    }
    if (BO.padDashT[k] > 0) { BO.padDashT[k] -= dt; Emit(PK_DOT, V2(BO.padX[k], BO_PAD_Y), V2(0, 0), 0.25f, 60, ColA(p->col, 0.6f), 0); }
    else {
        float target = in->move.x * 1500;
        BO.padV[k] += (target - BO.padV[k]) * (1 - expf(-18 * dt));
    }
    BO.padX[k] += BO.padV[k] * dt;
    if (BO.padX[k] < AL + hw) { BO.padX[k] = AL + hw; BO.padV[k] = 0; }
    if (BO.padX[k] > AR - hw) { BO.padX[k] = AR - hw; BO.padV[k] = 0; }
    // lasers
    bool fireBtn = in->btn[BTN_RT] || in->btn[BTN_RB] || in->btn[BTN_X];
    BO.laserCD[k] -= dt;
    if (BO.laserT[k] > 0 && fireBtn && BO.laserCD[k] <= 0 && W.phase == PH_FIGHT) {
        BO.laserCD[k] = 0.22f;
        for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 32; i++) if (!BO.las[i].active) {
            BO.las[i] = (Laser){ true, V2(BO.padX[k] + s * (hw - 10), BO_PAD_Y - 14), k }; break;
        }
        PlaySfx(SFX_LASER, 0.35f, frange(0.95f, 1.1f));
    }
    // timers
    if (BO.wideT[k] > 0) BO.wideT[k] -= dt;
    if (BO.laserT[k] > 0) BO.laserT[k] -= dt;
    if (BO.catchT[k] > 0) BO.catchT[k] -= dt;
    if (BO.shrinkT[k] > 0) BO.shrinkT[k] -= dt;
}

static void ApplyCapsule(int k, Capsule *c) {
    Vector2 at = V2(c->pos.x, BO_PAD_Y - 60);
    switch (c->type) {
        case BC_MULTI: {
            int n = 0; Ball *src[BO_MAX_BALLS];
            for (int i = 0; i < BO_MAX_BALLS; i++) if (BO.ball[i].active && BO.ball[i].stuck < 0) src[n++] = &BO.ball[i];
            if (n == 0) for (int i = 0; i < BO_MAX_BALLS; i++) if (BO.ball[i].active) { LaunchBall(&BO.ball[i]); src[n++] = &BO.ball[i]; }
            for (int i = 0; i < n; i++) for (int j = 0; j < 2; j++) {
                Ball *nb = NewBall(); if (!nb) break;
                *nb = *src[i]; nb->vel = VAng(atan2f(src[i]->vel.y, src[i]->vel.x) + (j ? 0.35f : -0.35f), BallSpeed());
            }
        } break;
        case BC_WIDE: BO.wideT[k] = 15; BO.shrinkT[k] = 0; break;
        case BC_LASER: BO.laserT[k] = 12; break;
        case BC_SLOW: BO.slowT = 10; break;
        case BC_FIRE: BO.fireT = 8; break;
        case BC_CATCH: BO.catchT[k] = 15; break;
        case BC_LIFE: BO.lives++; PlaySfx(SFX_LIFE, 0.7f, 1); break;
        case BC_SHRINK: BO.shrinkT[k] = 10; BO.wideT[k] = 0; break;
    }
    W.pl[k].pickups++;
    PlaySfx(c->type == BC_SHRINK ? SFX_DOWN : SFX_POWERUP, 0.55f, 1);
    AddText(at, BC_NAME[c->type], BC_COL[c->type], 40, 1.3f);
    Burst(at, 24, 100, 400, BC_COL[c->type], 0.5f, PK_SPARK);
    BreakoutAddScore(100, at, WHITE, false, k);
}

//------------------------------------------------------------------ flow
static void StartBreakoutLevel(int n) {
    BO.level = n; BO.levelTime = 0; BO.speedBoost = 0; BO.combo = 0;
    BuildLevel(n);
    for (int i = 0; i < BO_MAX_BALLS; i++) BO.ball[i].active = false;
    for (int i = 0; i < 10; i++) BO.cap[i].active = false;
    for (int i = 0; i < 32; i++) BO.las[i].active = false;
    BO.slowT = BO.fireT = 0;
    for (int k = 0; k < 2; k++) if (W.pl[k].active) StickBall(k);
    W.phase = PH_WAVEINTRO; W.phaseT = 0;
    W.track = (n % 2) ? 7 : 5;
    W.accentTarget = RowColor(n);
    PlaySfx(SFX_WAVE, 0.6f, 1);
}

static void StartBreakout(bool attract, int p2mode) {
    memset(&W, 0, sizeof(W)); memset(&BO, 0, sizeof(BO));
    FxClear(); GridInit();
    W.mode = MODE_BREAKOUT; W.attract = attract; W.timeScale = 1; W.camZoom = 1;
    W.accent = (Color){ 255, 60, 160, 255 };
    InitPlayer(&W.pl[0], 0, attract, attract ? -1 : (DeviceForPlayer(0) < 0 ? DEV_KB : DeviceForPlayer(0)), 1);
    W.pl[0].alive = true;
    bool two = attract || p2mode != 2;
    if (two) {
        int d2 = (attract || p2mode == 1) ? -1 : DeviceForPlayer(1);
        InitPlayer(&W.pl[1], 1, attract || p2mode == 1 || d2 < 0, d2, 1);
        W.pl[1].alive = true;
    }
    BO.players = two ? 2 : 1;
    BO.padX[0] = two ? ACX - 380 : ACX; BO.padX[1] = ACX + 380;
    BO.lives = 3; BO.nextLife = 50000;
    StartBreakoutLevel(attract ? 1 + rand() % 6 : 1);
}

static void BreakoutStep(float dt, float realDt) {
    W.accent = ColLerp(W.accent, W.accentTarget.a ? W.accentTarget : W.accent, realDt * 2);
    switch (W.phase) {
        case PH_WAVEINTRO:
            W.phaseT += realDt;
            if (W.phaseT > 1.6f) { W.phase = PH_FIGHT; W.phaseT = 0; }
            break;
        case PH_FIGHT:
            BO.levelTime += dt;
            if (BO.levelTime > 75) BO.speedBoost = fminf(BO.speedBoost + 4 * dt, 300);
            if (BO.bricksLeft <= 0) {
                W.phase = PH_WAVECLEAR; W.phaseT = 0;
                long bonus = 2000L * BO.level;
                BreakoutAddScore(bonus, V2(ACX, ACY + 60), C_GOLD, false, -2);
                char buf[40]; snprintf(buf, sizeof(buf), "LEVEL BONUS %ld", bonus);
                AddText(V2(ACX, ACY + 70), buf, C_GOLD, 48, 2.0f);
                PlaySfx(SFX_FANFARE, 0.5f, 1.2f);
                for (int i = 0; i < BO_MAX_BALLS; i++) if (BO.ball[i].active) { Explosion(BO.ball[i].pos, WHITE, 0.4f); BO.ball[i].active = false; }
                // anything steel left shatters for show
                for (int r = 0; r < BO_ROWS; r++) for (int c = 0; c < BO_COLS; c++) if (BO.br[r][c].alive) { BO.br[r][c].alive = false; Rectangle rc = BrickRect(r, c); Burst(V2(rc.x + rc.width / 2, rc.y + rc.height / 2), 10, 100, 400, BO.br[r][c].col, 0.5f, PK_SPARK); }
                GridForce(V2(ACX, ACY), 40, 1000);
            }
            break;
        case PH_WAVECLEAR:
            W.phaseT += realDt;
            if (W.phaseT > 2.4f) StartBreakoutLevel(BO.level + 1);
            break;
        case PH_GAMEOVER:
            W.phaseT += realDt;
            if (W.attract && W.phaseT > 3) A.attractT = 999;
            break;
    }
    for (int k = 0; k < 2; k++) {
        if (!W.pl[k].active) continue;
        if (W.pl[k].cpu) BreakoutAI(&W.pl[k], dt);
        if (W.phase == PH_GAMEOVER) { memset(&W.pl[k].in, 0, sizeof(PadRaw)); }
        PaddleUpdate(k, dt);
    }
    if (BO.slowT > 0) BO.slowT -= dt;
    if (BO.fireT > 0) BO.fireT -= dt;
    // brick appear animation, fuses, sliding rows
    for (int r = 0; r < BO_ROWS; r++) {
        if (BO.rowAmp[r] > 0) BO.rowOff[r] = sinf(W.time * 2 * PI * BO.rowFreq[r] + r) * BO.rowAmp[r];
        for (int c = 0; c < BO_COLS; c++) {
            Brick *b = &BO.br[r][c];
            if (!b->alive) continue;
            if (b->appear < 1) b->appear = fminf(1, b->appear + realDt * 3);
            b->hitFlash = Approach(b->hitFlash, 0, dt * 6);
            if (b->fuse > 0) { b->fuse -= dt; if (b->fuse <= 0) DestroyBrick(r, c, b->fuseOwner); }
        }
    }
    // balls
    if (W.phase == PH_FIGHT || W.phase == PH_WAVEINTRO) {
        for (int i = 0; i < BO_MAX_BALLS; i++) {
            Ball *b = &BO.ball[i];
            if (!b->active) continue;
            if (b->stuck >= 0) {
                int k = b->stuck;
                b->pos = V2(BO.padX[k] + b->stuckOff, BO_PAD_Y - BO_PAD_H / 2 - BO_BALL_R - 1);
                b->stuckOff = Clamp(b->stuckOff, -PadHW(k) + 6, PadHW(k) - 6);
                b->stuckT += dt;
                if (W.phase == PH_FIGHT && b->stuckT > (BO.catchT[k] > 0 ? 3.0f : 5.0f)) LaunchBall(b);
            } else {
                for (int s = 0; s < 4 && b->active; s++) BallStep(b, dt / 4);
                if (b->pos.y > AB + 40) {
                    b->active = false;
                    Burst(V2(b->pos.x, AB), 20, 100, 500, C_RED, 0.5f, PK_SPARK);
                    PlaySfx(SFX_DOWN, 0.5f, 1.4f);
                }
            }
            b->trailHead = (b->trailHead + 1) % BO_BALL_TRAIL; b->trail[b->trailHead] = b->pos;
            if (BO.fireT > 0 && b->stuck < 0) Emit(PK_DOT, b->pos, VAng(frange(0, 6.28f), 60), 0.35f, 30, BC_COL[BC_FIRE], 2);
        }
        if (W.phase == PH_FIGHT && CountBalls() == 0) {
            BO.combo = 0;
            if (BO.lives > 0) {
                BO.lives--;
                for (int k = 0; k < 2; k++) if (W.pl[k].active) StickBall(k);
                AddText(V2(ACX, ACY), BO.lives == 0 ? "LAST LIFE" : "BALL LOST", C_RED, 60, 1.4f);
                Kick(0.4f, 0.05f, 0.01f); Flash(C_RED, 0.2f);
                for (int k = 0; k < 2; k++) { BO.wideT[k] = BO.laserT[k] = BO.catchT[k] = 0; }
                BO.fireT = BO.slowT = 0;
            } else {
                W.phase = PH_GAMEOVER; W.phaseT = 0; A.endSel = 0;
                SlowMo(0.3f, 1.5f);
                PlaySfx(SFX_LOSE, 0.6f, 1);
                for (int r = 0; r < BO_ROWS; r++) for (int c = 0; c < BO_COLS; c++) if (BO.br[r][c].alive) BO.br[r][c].fuse = 0;
            }
        }
    }
    // capsules
    for (int i = 0; i < 10; i++) {
        Capsule *c = &BO.cap[i];
        if (!c->active) continue;
        c->t += dt; c->pos.y += 280 * dt;
        if (c->pos.y > AB + 30) { c->active = false; continue; }
        for (int k = 0; k < 2; k++) {
            if (!W.pl[k].active) continue;
            float hw = PadHW(k);
            if (fabsf(c->pos.x - BO.padX[k]) < hw + 30 && fabsf(c->pos.y - BO_PAD_Y) < 24) { c->active = false; ApplyCapsule(k, c); break; }
        }
    }
    // lasers
    for (int i = 0; i < 32; i++) {
        Laser *l = &BO.las[i];
        if (!l->active) continue;
        l->pos.y -= 1500 * dt;
        if (l->pos.y < AT) { l->active = false; continue; }
        int r = (int)((l->pos.y - (AT + 70)) / (BO_BH + BO_GAP));
        if (r < 0 || r >= BO_ROWS) continue;
        for (int c = 0; c < BO_COLS; c++) {
            if (!BO.br[r][c].alive) continue;
            if (CheckCollisionPointRec(l->pos, BrickRect(r, c))) { HitBrick(r, c, false, l->owner); l->active = false; Burst(l->pos, 5, 80, 250, C_RED, 0.25f, PK_SPARK); break; }
        }
    }
}

//------------------------------------------------------------------ drawing
static void BreakoutDraw(void) {
    GridDraw(ColLerp(C_GRID, W.accent, 0.2f), 0.7f);
    // brick bodies (alpha) then edges (additive)
    for (int r = 0; r < BO_ROWS; r++) for (int c = 0; c < BO_COLS; c++) {
        Brick *b = &BO.br[r][c];
        if (!b->alive || b->appear <= 0) continue;
        Rectangle rc = BrickRect(r, c);
        float k = b->appear; rc.y -= (1 - k) * 60;
        Color body = ColLerp(b->col, (Color){ 10, 10, 30, 255 }, b->type == BR_STEEL ? 0.55f : 0.72f);
        DrawRectangleRec(rc, ColA(body, 0.9f * k));
    }
    BeginBlendMode(BLEND_ADDITIVE);
    QLine(V2(AL - 4, AT - 4), V2(AR + 4, AT - 4), 4, ColA(W.accent, 0.9f));
    QLine(V2(AL - 4, AT - 4), V2(AL - 4, AB + 30), 4, ColA(W.accent, 0.9f));
    QLine(V2(AR + 4, AT - 4), V2(AR + 4, AB + 30), 4, ColA(W.accent, 0.9f));
    QLine(V2(AL - 4, AT - 4), V2(AR + 4, AT - 4), 12, ColA(W.accent, 0.15f));
    // danger line
    for (float x = AL; x < AR; x += 50) QLine(V2(x, AB + 20), V2(x + 24, AB + 20), 2, ColA(C_RED, 0.35f));
    for (int r = 0; r < BO_ROWS; r++) for (int c = 0; c < BO_COLS; c++) {
        Brick *b = &BO.br[r][c];
        if (!b->alive || b->appear <= 0) continue;
        Rectangle rc = BrickRect(r, c);
        float k = b->appear; rc.y -= (1 - k) * 60;
        Color ec = ColLerp(b->col, WHITE, b->hitFlash * 0.8f);
        if (b->type == BR_EXPLOSIVE) ec = ColLerp(ec, C_GOLD, 0.5f + 0.5f * sinf(A.t * 10 + c));
        DrawRectangleLinesEx(rc, 2.5f, ColA(ec, k));
        DrawRectangleLinesEx((Rectangle){ rc.x + 4, rc.y + 4, rc.width - 8, rc.height - 8 }, 1, ColA(ec, 0.35f * k));
        Vector2 ctr = V2(rc.x + rc.width / 2, rc.y + rc.height / 2);
        if (b->type == BR_TOUGH) {
            for (int h = 0; h < b->hp; h++) QDiscV(V2(ctr.x - (b->hp - 1) * 9 + h * 18, ctr.y), 4, ColA(ec, k));
            if (b->hp < b->maxHp) { QLine(V2(rc.x + 20, rc.y + 6), V2(rc.x + 48, rc.y + 30), 2, ColA(WHITE, 0.5f)); QLine(V2(rc.x + 48, rc.y + 30), V2(rc.x + 70, rc.y + 12), 2, ColA(WHITE, 0.5f)); }
        } else if (b->type == BR_EXPLOSIVE) {
            QLine(V2(ctr.x - 10, ctr.y - 10), V2(ctr.x + 10, ctr.y + 10), 3, ColA(ec, k));
            QLine(V2(ctr.x - 10, ctr.y + 10), V2(ctr.x + 10, ctr.y - 10), 3, ColA(ec, k));
            Glow(ctr, 80, ColA(b->col, 0.25f * k));
        } else if (b->type == BR_STEEL) {
            float sh = fmodf(A.t * 0.6f + c * 0.07f, 2.0f);
            if (sh < 1) QLine(V2(rc.x + sh * rc.width, rc.y + 2), V2(rc.x + sh * rc.width - 16, rc.y + rc.height - 2), 4, ColA(WHITE, 0.35f * k));
        }
    }
    // capsules
    for (int i = 0; i < 10; i++) {
        Capsule *cp = &BO.cap[i];
        if (!cp->active) continue;
        Color c = BC_COL[cp->type];
        Rectangle rc = { cp->pos.x - 34, cp->pos.y - 13, 68, 26 };
        Glow(cp->pos, 110, ColA(c, 0.35f));
        DrawRectangleLinesEx(rc, 3, c);
        DrawRectangleLinesEx((Rectangle){ rc.x - 3, rc.y - 3, rc.width + 6, rc.height + 6 }, 6, ColA(c, 0.2f));
    }
    // lasers
    for (int i = 0; i < 32; i++) if (BO.las[i].active) {
        Vector2 p = BO.las[i].pos;
        QLine(p, V2(p.x, p.y + 30), 8, ColA(C_RED, 0.3f)); QLine(p, V2(p.x, p.y + 30), 3, C_RED); Glow(p, 30, ColA(WHITE, 0.6f));
    }
    FxDraw();
    // balls
    for (int i = 0; i < BO_MAX_BALLS; i++) {
        Ball *b = &BO.ball[i];
        if (!b->active) continue;
        Color bc = BO.fireT > 0 ? BC_COL[BC_FIRE] : (b->lastPad >= 0 ? ColLerp(WHITE, W.pl[b->lastPad].col, 0.3f) : WHITE);
        for (int t = 0; t < BO_BALL_TRAIL - 1; t++) {
            int a = (b->trailHead - t + BO_BALL_TRAIL) % BO_BALL_TRAIL, c = (b->trailHead - t - 1 + BO_BALL_TRAIL) % BO_BALL_TRAIL;
            float k = 1 - (float)t / BO_BALL_TRAIL;
            QLine(b->trail[a], b->trail[c], BO_BALL_R * 1.6f * k, ColA(bc, 0.3f * k));
        }
        Glow(b->pos, 80, ColA(bc, 0.6f));
        QDisc(b->pos, BO_BALL_R, bc, 16);
        if (b->stuck >= 0 && fmodf(A.t * 3, 1) < 0.6f) {
            Vector2 dir = VAng(-PI / 2 + Clamp(b->stuckOff / PadHW(b->stuck), -1, 1) * 0.9f, 1);
            for (int d = 1; d <= 4; d++) Glow(Vector2Add(b->pos, Vector2Scale(dir, 30.0f * d)), 14, ColA(WHITE, 0.6f - d * 0.12f));
        }
    }
    // paddles
    for (int k = 0; k < 2; k++) {
        Player *p = &W.pl[k];
        if (!p->active) continue;
        float hw = PadHW(k);
        Rectangle pr = { BO.padX[k] - hw, BO_PAD_Y - BO_PAD_H / 2, hw * 2, BO_PAD_H };
        Color c = ColLerp(p->col, WHITE, BO.padFlash[k] * 0.6f);
        Glow(V2(BO.padX[k], BO_PAD_Y), hw * 2.4f, ColA(p->col, 0.3f));
        DrawRectangleRec(pr, ColA(p->col, 0.25f));
        DrawRectangleLinesEx((Rectangle){ pr.x - 3, pr.y - 3, pr.width + 6, pr.height + 6 }, 7, ColA(c, 0.25f));
        DrawRectangleLinesEx(pr, 3, c);
        QLine(V2(pr.x + 8, BO_PAD_Y), V2(pr.x + pr.width - 8, BO_PAD_Y), 2, ColA(WHITE, 0.6f));
        if (BO.laserT[k] > 0) for (int s = -1; s <= 1; s += 2) { Vector2 g = V2(BO.padX[k] + s * (hw - 10), BO_PAD_Y - 14); QLine(g, V2(g.x, g.y - 14), 6, C_RED); }
        if (BO.catchT[k] > 0) QLine(V2(pr.x, pr.y - 2), V2(pr.x + pr.width, pr.y - 2), 3, ColA(C_GREEN, 0.6f + 0.4f * sinf(A.t * 8)));
    }
    EndBlendMode();
    for (int i = 0; i < 10; i++) if (BO.cap[i].active) TxtC(fUI, BC_LETTER[BO.cap[i].type], BO.cap[i].pos.x, BO.cap[i].pos.y + 1, 26, WHITE);
    FxDrawTexts();
}

static void BreakoutHud(void) {
    char buf[64];
    snprintf(buf, sizeof(buf), "%ld", BO.score);
    TxtC(fBig, buf, VW / 2, 46, 76, WHITE);
    snprintf(buf, sizeof(buf), W.attract ? "DEMO" : "LEVEL %d", BO.level);
    TxtC(fUI, buf, VW / 2, 96, 30, C_DIM);
    Txt(fUI, "LIVES", 60, 40, 28, C_DIM, 0);
    for (int i = 0; i < BO.lives && i < 12; i++) { QDiscV(V2(150 + i * 30, 40), 10, WHITE); }
    int mult = 1 + BO.combo / 5; if (mult > 8) mult = 8;
    if (BO.combo >= 5) { snprintf(buf, sizeof(buf), "COMBO x%d", mult); Txt(fUI, buf, 60, 84, 34, C_GOLD, 0); }
    // active effects
    float x = VW - 60; float y = 40;
    struct { float t; int c; } fx[] = { { BO.slowT, BC_SLOW }, { BO.fireT, BC_FIRE } };
    for (int i = 0; i < 2; i++) if (fx[i].t > 0) { snprintf(buf, sizeof(buf), "%s %.0f", BC_NAME[fx[i].c], ceilf(fx[i].t)); Txt(fUI, buf, x, y, 28, BC_COL[fx[i].c], 2); y += 34; }
    for (int k = 0; k < 2; k++) {
        if (!W.pl[k].active) continue;
        float tx = k == 0 ? 520 : VW - 520;
        snprintf(buf, sizeof(buf), "%s%s", k == 0 ? "CYAN" : "MAGENTA", W.pl[k].cpu ? " CPU" : "");
        Txt(fUI, buf, tx, 40, 28, W.pl[k].col, k == 0 ? 0 : 2);
        if (BO.players > 1) {
            float nw = TxtW(fUI, buf, 28);
            Txt(fUI, TextFormat("%ld", W.pl[k].score), k == 0 ? tx + nw + 18 : tx - nw - 18, 40, 30, WHITE, k == 0 ? 0 : 2);
        }
        float yy = 76;
        struct { float t; int c; } pf[] = { { BO.wideT[k], BC_WIDE }, { BO.laserT[k], BC_LASER }, { BO.catchT[k], BC_CATCH }, { BO.shrinkT[k], BC_SHRINK } };
        for (int i = 0; i < 4; i++) if (pf[i].t > 0) {
            snprintf(buf, sizeof(buf), "%s %.0f", BC_NAME[pf[i].c], ceilf(pf[i].t));
            Txt(fUI, buf, tx, yy, 24, BC_COL[pf[i].c], k == 0 ? 0 : 2); yy += 26;
            if (yy > 110) break;
        }
    }
}

static void BreakoutOverlay(void) {
    char buf[48];
    if (W.phase == PH_WAVEINTRO) {
        float a = W.phaseT < 0.3f ? W.phaseT / 0.3f : (W.phaseT > 1.2f ? (1.6f - W.phaseT) / 0.4f : 1);
        snprintf(buf, sizeof(buf), "LEVEL %d", BO.level);
        BigCenter(buf, ACY + 120, 130, WHITE, 1, a);
        bool stuck = false; for (int i = 0; i < BO_MAX_BALLS; i++) if (BO.ball[i].active && BO.ball[i].stuck >= 0) stuck = true;
        if (stuck && !W.attract) TxtC(fUI, "PRESS A TO LAUNCH", VW / 2, ACY + 220, 40, ColA(C_GOLD, a));
    } else if (W.phase == PH_WAVECLEAR) {
        BigCenter("LEVEL CLEAR", ACY - 20, 120, C_GREEN, 1, Clamp(W.phaseT * 3, 0, 1));
    } else if (W.phase == PH_FIGHT && !W.attract) {
        bool stuck = false; for (int i = 0; i < BO_MAX_BALLS; i++) if (BO.ball[i].active && BO.ball[i].stuck >= 0 && !W.pl[BO.ball[i].stuck].cpu && BO.catchT[BO.ball[i].stuck] <= 0) stuck = true;
        if (stuck) TxtC(fUI, "PRESS A TO LAUNCH", VW / 2, BO_PAD_Y - 120, 36, ColA(C_GOLD, 0.6f + 0.4f * sinf(A.t * 6)));
    }
}
