// NEON CLASH - CPU opponents / partners. They drive the same virtual pad a human does.

static const float AI_AIMERR[3] = { 0.40f, 0.10f, 0.035f };
static const float AI_TURN[3]   = { 2.5f, 7.0f, 14.0f };
static const float AI_DODGE[3]  = { 0.0f, 0.45f, 0.9f };
static const float AI_REACT[3]  = { 0.8f, 0.24f, 0.08f };
static const float AI_LEAD[3]   = { 0.0f, 0.7f, 1.0f };

static float WeaponSpeed(int w) {
    switch (w) { case W_SPREAD: return 1000; case W_RAPID: return 1350; case W_RAIL: return 100000; case W_HOMING: return 700; default: return 1150; }
}

static bool AIThreat(Player *p, Vector2 *dodge, float *urgency) {
    float bestT = 1e9f; bool found = false;
    for (int i = 0; i < MAX_BULLETS; i++) {
        Bullet *b = &W.bullets[i];
        if (!b->active) continue;
        if (W.mode == MODE_VS && b->owner == p->idx) continue;
        if (W.mode == MODE_COOP && b->kind != BK_ENEMY) continue;
        Vector2 rel = Vector2Subtract(p->pos, b->pos);
        float vv = Vector2DotProduct(b->vel, b->vel);
        if (vv < 1) continue;
        float t = Vector2DotProduct(rel, b->vel) / vv;
        if (t < 0 || t > 0.5f) continue;
        Vector2 closest = Vector2Subtract(rel, Vector2Scale(b->vel, t));
        float dist = Vector2Length(closest);
        if (dist < 50 && t < bestT) {
            bestT = t; found = true;
            *dodge = dist > 2 ? Vector2Scale(closest, 1.0f / dist) : VPerp(Vector2Normalize(b->vel));
        }
    }
    if (urgency) *urgency = found ? 1.0f - bestT / 0.5f : 0;
    return found;
}

static Vector2 AIChooseMove(Player *p, Vector2 desired) {
    float mag = Vector2Length(desired);
    if (mag < 0.05f) return V2(0, 0);
    Vector2 dn = Vector2Scale(desired, 1.0f / mag);
    float bestS = -1e9f; Vector2 best = dn;
    float ix = W.stormInset, iy = W.stormInset * 0.55f;
    Rectangle safe = { AL + ix + 30, AT + iy + 30, (AR - AL) - 2 * ix - 60, (AB - AT) - 2 * iy - 60 };
    for (int i = 0; i < 16; i++) {
        Vector2 d = VAng(i * 2 * PI / 16, 1);
        float s = Vector2DotProduct(d, dn) * 2.0f;
        Vector2 p1 = Vector2Add(p->pos, Vector2Scale(d, 60)), p2 = Vector2Add(p->pos, Vector2Scale(d, 140));
        if (PointBlocked(p1, PLAYER_R + 6)) s -= 4;
        else if (PointBlocked(p2, PLAYER_R + 2)) s -= 1.3f;
        if (W.stormInset > 0 && !CheckCollisionPointRec(p2, safe)) s -= 2.5f;
        if (W.hasWell && Vector2Distance(p2, WellPos()) < 190) s -= 3;
        s += Vector2DotProduct(d, p->ai.moveDir) * 0.3f;
        if (s > bestS) { bestS = s; best = d; }
    }
    return Vector2Scale(best, fminf(1.0f, mag));
}

static PowerUp *NearestPowerUp(Vector2 pos, float *dist) {
    PowerUp *best = NULL; float bd = 1e9f;
    for (int i = 0; i < MAX_POWERUPS; i++) {
        if (!W.pu[i].active) continue;
        float d = Vector2Distance(W.pu[i].pos, pos);
        if (d < bd) { bd = d; best = &W.pu[i]; }
    }
    if (dist) *dist = bd;
    return best;
}

static void AIAimAt(Player *p, Vector2 tpos, Vector2 tvel, float dt, float *errOut) {
    AIState *ai = &p->ai; int df = ai->diff;
    float d = Vector2Distance(p->pos, tpos);
    float th = d / WeaponSpeed(p->weapon);
    Vector2 aimPt = Vector2Add(tpos, Vector2Scale(tvel, th * AI_LEAD[df]));
    ai->wobbleT += dt;
    float want = atan2f(aimPt.y - p->pos.y, aimPt.x - p->pos.x) + sinf(ai->wobbleT * 2.3f + p->idx * 1.7f) * AI_AIMERR[df];
    float turn = AI_TURN[df] * dt;
    ai->aimAng += Clamp(AngDiff(ai->aimAng, want), -turn, turn);
    p->in.aim = VAng(ai->aimAng, 1);
    if (errOut) *errOut = fabsf(AngDiff(ai->aimAng, want));
}

static void AIThinkVersus(Player *p, float dt) {
    AIState *ai = &p->ai; PadRaw *o = &p->in; int df = ai->diff;
    Player *t = &W.pl[1 - p->idx];
    ai->strafeT -= dt; ai->dashLock -= dt;
    if (ai->strafeT <= 0) { if (frand() < 0.6f) ai->strafeDir = -ai->strafeDir; ai->strafeT = frange(1.0f, 2.8f); }
    if (!t->alive) { o->move = AIChooseMove(p, Vector2Scale(Vector2Subtract(V2(ACX, ACY), p->pos), 1.0f / 600)); return; }

    Vector2 to = Vector2Subtract(t->pos, p->pos);
    float d = Vector2Length(to) + 0.001f;
    Vector2 dir = Vector2Scale(to, 1.0f / d), side = Vector2Scale(VPerp(dir), ai->strafeDir);
    bool los = LineOfSight(p->pos, t->pos);
    float pref = p->weapon == W_RAIL ? 620 : p->weapon == W_SPREAD ? 250 : p->weapon == W_RAPID ? 380 : 440;
    if (p->hp < 4 && df > 0) pref += 150;
    Vector2 desired;
    if (!los) desired = Vector2Add(dir, Vector2Scale(side, 0.9f));
    else {
        float radial = Clamp((d - pref) / 150.0f, -1, 1);
        desired = Vector2Add(Vector2Scale(dir, radial), Vector2Scale(side, 0.9f));
    }
    float pd; PowerUp *pu = NearestPowerUp(p->pos, &pd);
    if (pu && pd < 650 && pd < Vector2Distance(t->pos, pu->pos) + 120)
        desired = Vector2Add(Vector2Scale(desired, 0.4f), Vector2Scale(Vector2Normalize(Vector2Subtract(pu->pos, p->pos)), 1.6f));
    if (W.stormInset > 0) desired = Vector2Add(desired, Vector2Scale(Vector2Normalize(Vector2Subtract(V2(ACX, ACY), p->pos)), W.stormInset / 250.0f));

    Vector2 dodge; float urg;
    if (AIThreat(p, &dodge, &urg)) {
        desired = Vector2Add(Vector2Scale(dodge, 2.5f), Vector2Scale(desired, 0.3f));
        if (ai->dashLock <= 0 && p->dashCD <= 0 && urg > 0.45f) {
            if (frand() < AI_DODGE[df]) { o->btn[BTN_A] = true; }
            ai->dashLock = 0.45f;
        }
    }
    Vector2 mv = AIChooseMove(p, desired);
    if (df == 0) mv = Vector2Scale(mv, 0.7f);
    ai->moveDir = mv; o->move = mv;

    float err; AIAimAt(p, t->pos, t->vel, dt, &err);
    if (los) ai->reactT += dt; else ai->reactT = 0;
    bool fire = los && ai->reactT > AI_REACT[df] && err < (p->weapon == W_RAIL ? 0.06f : 0.25f) && d < 1250;
    if (df == 0 && fmodf(ai->wobbleT, 2.2f) > 1.0f) fire = false;
    if (t->spawnT > 0) fire = false;
    o->aimMag = fire ? 1.0f : 0.4f;
}

static void AIThinkCoop(Player *p, float dt) {
    AIState *ai = &p->ai; PadRaw *o = &p->in; int df = ai->diff;
    ai->dashLock -= dt;
    Vector2 desired = Vector2Scale(Vector2Subtract(V2(ACX, ACY), p->pos), 1.0f / 900);
    Enemy *target = NULL; float bestScore = 1e9f; bool danger = false;
    for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy *e = &W.en[i];
        if (!e->active) continue;
        Vector2 to = Vector2Subtract(e->pos, p->pos);
        float d = Vector2Length(to) + 0.01f;
        float range = e->type == E_WELL ? 420 : 340;
        if (d < range) {
            float k = (range - d) / range;
            desired = Vector2Subtract(desired, Vector2Scale(to, (k * k * 3.2f * (e->spawnT > 0 ? 0.5f : 1.0f)) / d));
        }
        if (e->spawnT <= 0 && d < 80 + e->radius) danger = true;
        if (e->spawnT > 0) continue;
        float sc = d - (e->type == E_GUNNER ? 150 : 0);
        if (sc < bestScore) { bestScore = sc; target = e; }
    }
    // partner: revive them if they're down, stay in tether range when someone is hurt
    Player *mate = &W.pl[1 - p->idx];
    if (mate->active && mate->downed) {
        Vector2 to = Vector2Subtract(mate->pos, p->pos); float d = Vector2Length(to) + 0.01f;
        if (d > 60) desired = Vector2Add(Vector2Scale(desired, 0.4f), Vector2Scale(to, (d > 140 ? 3.0f : 1.5f) / d));
        else desired = Vector2Scale(desired, 0.15f);
    } else if (mate->active && mate->alive) {
        Vector2 to = Vector2Subtract(mate->pos, p->pos); float d = Vector2Length(to) + 0.01f;
        bool hurt = p->hp < p->maxHp || mate->hp < mate->maxHp;
        if (hurt && d > 220) desired = Vector2Add(desired, Vector2Scale(to, 1.3f / d));
        else if (d < 120) desired = Vector2Subtract(desired, Vector2Scale(to, 0.6f * (120 - d) / 120 / d));
    }
    float pd; PowerUp *pu = NearestPowerUp(p->pos, &pd);
    if (pu && pd < 520) desired = Vector2Add(desired, Vector2Scale(Vector2Normalize(Vector2Subtract(pu->pos, p->pos)), 1.1f));
    Vector2 dodge; float urg;
    if (AIThreat(p, &dodge, &urg)) desired = Vector2Add(desired, Vector2Scale(dodge, 2.5f));
    if ((danger || urg > 0.6f) && p->dashCD <= 0 && ai->dashLock <= 0) { o->btn[BTN_A] = true; ai->dashLock = 0.4f; }
    if (Vector2Length(desired) < 0.15f) desired = Vector2Add(desired, VAng(W.time * 0.7f + p->idx * 3, 0.4f));
    Vector2 mv = AIChooseMove(p, desired);
    ai->moveDir = mv; o->move = mv;
    if (target) {
        float err; AIAimAt(p, target->pos, target->vel, dt, &err);
        o->aimMag = err < 0.3f ? 1.0f : 0.4f;
        (void)df;
    } else o->aimMag = 0;
}

static void AIThink(Player *p, float dt) {
    memset(&p->in, 0, sizeof(p->in));
    if (!p->alive) return;
    if (W.mode == MODE_VS) AIThinkVersus(p, dt); else AIThinkCoop(p, dt);
}
