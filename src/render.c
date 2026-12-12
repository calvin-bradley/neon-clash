// NEON CLASH - world and HUD drawing


static Rectangle WallDrawRect(const Wall *wl) {
    float k = wl->rise; k = k * k * (3 - 2 * k);
    Rectangle r = wl->r;
    float w = r.width * (0.3f + 0.7f * k), h = r.height * k;
    return (Rectangle){ r.x + (r.width - w) / 2, r.y + (r.height - h) / 2, w, h };
}

static void DrawWalls(void) {
    for (int i = 0; i < W.nWalls; i++) {
        if (W.walls[i].rise < 0.01f) continue;
        DrawRectangleRec(WallDrawRect(&W.walls[i]), (Color){ 8, 9, 26, (unsigned char)(240 * fminf(1, W.walls[i].rise * 1.5f)) });
    }
    // storm fill
    if ((W.mode == MODE_VS || W.mode == MODE_COOP) && W.stormInset > 0) {
        float ix = W.stormInset, iy = W.stormInset * 0.55f;
        Color sc = ColA(C_RED, 0.16f + 0.05f * sinf(A.t * 8));
        DrawRectangleRec((Rectangle){ AL, AT, AR - AL, iy }, sc);
        DrawRectangleRec((Rectangle){ AL, AB - iy, AR - AL, iy }, sc);
        DrawRectangleRec((Rectangle){ AL, AT + iy, ix, AB - AT - 2 * iy }, sc);
        DrawRectangleRec((Rectangle){ AR - ix, AT + iy, ix, AB - AT - 2 * iy }, sc);
    }
}

static void DrawNeonRect(Rectangle r, Color c, float bright) {
    DrawRectangleLinesEx((Rectangle){ r.x - 3, r.y - 3, r.width + 6, r.height + 6 }, 8, ColA(c, 0.18f * bright));
    DrawRectangleLinesEx(r, 3.5f, ColA(c, bright));
    DrawRectangleLinesEx((Rectangle){ r.x + 1, r.y + 1, r.width - 2, r.height - 2 }, 1.2f, ColA(ColLerp(c, WHITE, 0.7f), bright));
}

static void DrawWallEdges(void) {
    Color c = W.accent;
    DrawNeonRect((Rectangle){ AL - 4, AT - 4, AR - AL + 8, AB - AT + 8 }, c, 0.9f);
    for (int i = 0; i < W.nWalls; i++) {
        const Wall *wl = &W.walls[i];
        if (wl->rise < 0.01f) continue;
        Rectangle r = WallDrawRect(wl);
        float hot = wl->rise < 1 ? (1 - wl->rise) * 1.5f : 0;
        DrawNeonRect(r, ColLerp(c, WHITE, hot * 0.5f), fminf(1, wl->rise * 1.4f));
        if (hot > 0) Glow(V2(r.x + r.width / 2, r.y + r.height / 2), fmaxf(r.width, r.height) * 1.6f, ColA(c, 0.3f * hot));
        Rectangle in = { r.x + 9, r.y + 9, r.width - 18, r.height - 18 };
        if (in.width > 4 && in.height > 4) DrawRectangleLinesEx(in, 1.5f, ColA(c, 0.35f * wl->rise));
        if (wl->moveAmp > 0 && wl->moveAxis == 2) {   // orbiting blocks leave a short comet trail
            float th = W.time * 2 * PI * wl->moveFreq + wl->movePhase, dir = wl->moveFreq > 0 ? -1.0f : 1.0f;
            for (int k = 1; k <= 5; k++) {
                float t2 = th + dir * k * 0.06f;
                Glow(V2(ACX + cosf(t2) * wl->moveAmp, ACY + sinf(t2) * wl->moveAmp2), 40 - k * 5, ColA(c, 0.25f - k * 0.04f));
            }
        }
        if (wl->moveAmp > 0 && wl->moveAxis < 2) {   // shifting walls get chevrons along their travel axis
            Vector2 cc = V2(r.x + r.width / 2, r.y + r.height / 2);
            float ph = fmodf(A.t * 2, 1);
            for (int s = -1; s <= 1; s += 2) {
                Vector2 dir = wl->moveAxis == 0 ? V2((float)s, 0) : V2(0, (float)s);
                Vector2 tip = Vector2Add(cc, Vector2Scale(dir, (wl->moveAxis == 0 ? r.width : r.height) / 2 + 18 + ph * 10));
                Vector2 side = Vector2Scale(VPerp(dir), 9);
                QLine(Vector2Add(Vector2Subtract(tip, Vector2Scale(dir, 9)), side), tip, 3, ColA(c, 0.7f));
                QLine(Vector2Subtract(Vector2Subtract(tip, Vector2Scale(dir, 9)), side), tip, 3, ColA(c, 0.7f));
            }
        }
    }
    if ((W.mode == MODE_VS || W.mode == MODE_COOP) && W.stormInset > 0) {
        float ix = W.stormInset, iy = W.stormInset * 0.55f;
        Rectangle in = { AL + ix, AT + iy, (AR - AL) - 2 * ix, (AB - AT) - 2 * iy };
        DrawNeonRect(in, C_RED, 0.7f + 0.3f * sinf(A.t * 10));
    }
}

static void DrawWell(void) {
    if (!W.hasWell) return;
    Vector2 c = WellPos();
    float p = W.wellPulse;
    Glow(c, 420 + sinf(p * 4) * 30, ColA(ARENA_COL[3], 0.35f));
    for (int i = 0; i < 4; i++) {
        float r = 50 + fmodf(p * 60 + i * 45, 180);
        NeonCircle(c, r, ARENA_COL[3], 0.5f * (1 - (r - 50) / 180), 36);
    }
    NeonCircle(c, 50, WHITE, 1, 40);
    QDiscV(c, 44, (Color){ 0, 0, 0, 255 });
    for (int i = 0; i < 8; i++) {
        float a = p * 2 + i * PI / 4;
        QLine(Vector2Add(c, VAng(a, 58)), Vector2Add(c, VAng(a + 0.3f, 72)), 3, ColA(ARENA_COL[3], 0.8f));
    }
}

static void DrawPowerUps(void) {
    for (int i = 0; i < MAX_POWERUPS; i++) {
        PowerUp *u = &W.pu[i];
        if (!u->active) continue;
        float blink = u->life < 3 ? (fmodf(u->life * 6, 1) < 0.5f ? 0.3f : 1) : 1;
        float s = 1 + 0.1f * sinf(u->t * 6);
        if (u->t < 0.3f) s *= u->t / 0.3f;
        Color c = PU_COL[u->type];
        Vector2 hex[6]; for (int k = 0; k < 6; k++) hex[k] = VAng(k * PI / 3, 30);
        Glow(u->pos, 140 * s, ColA(c, 0.35f * blink));
        NeonPoly(hex, 6, u->pos, u->t * 1.5f, s, c, blink);
        NeonPoly(hex, 6, u->pos, -u->t * 2.0f, s * 0.6f, c, blink * 0.6f);
    }
}

static void DrawPowerUpLetters(void) {
    for (int i = 0; i < MAX_POWERUPS; i++) {
        PowerUp *u = &W.pu[i];
        if (!u->active || u->t < 0.2f) continue;
        float blink = u->life < 3 ? (fmodf(u->life * 6, 1) < 0.5f ? 0.3f : 1) : 1;
        TxtC(fUI, PU_LETTER[u->type], u->pos.x, u->pos.y + 2, 34, ColA(WHITE, blink));
    }
}

static void DrawEnemy(Enemy *e) {
    Color c = ColLerp(E_COL[e->type], WHITE, e->hitFlash * 0.8f);
    float r = e->radius;
    if (e->spawnT > 0) {
        float k = e->spawnT;
        float blink = fmodf(k * 10, 1) < 0.5f ? 1 : 0.4f;
        NeonCircle(e->pos, r * (1 + k * 3), c, (1 - k * 0.8f) * blink, 20);
        Glow(e->pos, r * 3, ColA(c, 0.3f * (1 - k)));
        return;
    }
    if (!IsBoss(e->type)) Glow(e->pos, r * 4.5f, ColA(c, 0.28f));
    if (e->elite) {   // gold crown ring marks the tough ones
        NeonCircle(e->pos, r * 1.55f, C_GOLD, 0.55f + 0.25f * sinf(e->t * 6), 18);
        for (int k = 0; k < 3; k++) { float a = e->t * 2 + k * 2.094f; QDiscV(Vector2Add(e->pos, VAng(a, r * 1.55f)), 4, C_GOLD); }
    }
    switch (e->type) {
        case E_CHARGER: {
            Vector2 sh[4] = { { 1.3f, 0 }, { -0.6f, -0.9f }, { -0.2f, 0 }, { -0.6f, 0.9f } };
            if (e->state == 1) {   // wind-up: flashing lane shows where it will go
                float blink = fmodf(e->stateT * 12, 1) < 0.5f ? 1 : 0.35f;
                Vector2 nrm; float dist = fminf(Raycast(e->pos, e->aimDir, &nrm), 600);
                Vector2 end = Vector2Add(e->pos, Vector2Scale(e->aimDir, dist));
                QLine(e->pos, end, r * 2.0f, ColA(c, 0.10f * blink));
                QLine(e->pos, end, 2, ColA(c, 0.6f * blink));
                c = ColLerp(c, WHITE, 0.5f * blink);
            }
            NeonPoly(sh, 4, e->pos, e->angle, r, c, 1);
            NeonPoly(sh, 4, e->pos, e->angle, r * 0.45f, WHITE, e->state == 2 ? 1 : 0.5f);
        } break;
        case E_SNIPER: {
            if (e->state == 1) {
                Vector2 nrm; float dist = Raycast(e->pos, e->aimDir, &nrm);
                Vector2 end = Vector2Add(e->pos, Vector2Scale(e->aimDir, dist));
                bool locked = e->stateT < 0.3f;
                float k = 1 - e->stateT / 1.2f;
                Color lc = locked ? (Color){ 255, 40, 40, 255 } : (Color){ 255, 80, 80, 255 };
                float a = locked ? (fmodf(e->stateT * 30, 1) < 0.5f ? 1 : 0.5f) : 0.25f + 0.4f * k;
                QLine(e->pos, end, locked ? 3.5f : 1.6f, ColA(lc, a));
                Glow(end, 30, ColA(lc, a * 0.8f));
            }
            Vector2 dm[4] = { { 1.4f, 0 }, { 0, -0.6f }, { -0.9f, 0 }, { 0, 0.6f } };
            NeonPoly(dm, 4, e->pos, e->angle, r, c, 1);
            NeonCircle(e->pos, r * 0.3f, (Color){ 255, 50, 50, 255 }, 1, 10);
        } break;
        case E_WARDEN: {
            bool phased = e->state == 2;
            float a = phased ? 0.25f + 0.25f * sinf(e->t * 30) : 1;
            Glow(e->pos, r * 4.5f, ColA(c, 0.32f * a));
            Vector2 hex[6]; for (int k = 0; k < 6; k++) hex[k] = VAng(k * PI / 3, 1);
            NeonPoly(hex, 6, e->pos, e->angle, r, ColA(c, a), 1);
            NeonPoly(hex, 6, e->pos, -e->angle * 1.5f, r * 0.6f, ColA(ColLerp(c, WHITE, 0.4f), a), 0.8f);
            QDiscV(e->pos, r * 0.18f, ColA(WHITE, a));
            if (e->state == 0) {
                for (int k = 0; k < WardenBeams(); k++) {
                    Vector2 end = WardenBeamEnd(e, k);
                    if (e->aux == 0) {   // telegraph
                        float bl = fmodf(e->stateT * 10, 1) < 0.5f ? 0.7f : 0.25f;
                        QLine(e->pos, end, 2, ColA(c, bl));
                    } else {
                        QLine(e->pos, end, 40, ColA(c, 0.12f));
                        QLine(e->pos, end, 16, ColA(c, 0.6f));
                        QLine(e->pos, end, 5, WHITE);
                        Glow(end, 60, ColA(c, 0.7f));
                    }
                }
            }
            if (phased) {   // where it'll land
                NeonCircle(e->aimDir, r, ColA(c, 0.5f), 0.6f, 20);
                QLine(e->pos, e->aimDir, 2, ColA(c, 0.3f));
            }
        } break;
        case E_HYDRA: {
            Glow(e->pos, r * 4.5f, ColA(c, 0.3f));
            Vector2 pent[5]; for (int k = 0; k < 5; k++) pent[k] = VAng(k * 2 * PI / 5, 1);
            NeonPoly(pent, 5, e->pos, e->angle, r, c, 1);
            NeonPoly(pent, 5, e->pos, -e->angle * 2, r * 0.55f, e->state == 1 ? C_GOLD : ColLerp(c, WHITE, 0.3f), 0.9f);
            if (e->state == 0) {   // armour shell while pods live
                NeonCircle(e->pos, r + 18, ColA(ColLerp(c, WHITE, 0.3f), 0.7f + 0.2f * sinf(e->t * 5)), 0.9f, 36);
                int hi = (int)(e - W.en);
                for (int i = 0; i < MAX_ENEMIES; i++) {
                    Enemy *p = &W.en[i];
                    if (p->active && p->type == E_POD && p->link == hi && p->spawnT <= 0) QLine(e->pos, p->pos, 3, ColA(E_COL[E_POD], 0.35f));
                }
            } else {
                QDiscV(e->pos, r * 0.25f, ColLerp(C_GOLD, WHITE, 0.5f + 0.5f * sinf(e->t * 12)));
                NeonCircle(e->pos, r + 8, ColA(C_GOLD, 0.5f + 0.5f * sinf(e->t * 12)), 0.6f, 30);
            }
        } break;
        case E_POD: {
            Vector2 sq[4] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };
            NeonPoly(sq, 4, e->pos, e->t * 2, r, c, 1);
            NeonCircle(e->pos, r * 0.45f, WHITE, 0.7f, 10);
        } break;
        case E_BRUTE: {
            Glow(e->pos, r * 4, ColA(c, 0.3f));
            Vector2 body[6] = { { 0.9f, -0.7f }, { 0.9f, 0.7f }, { -0.3f, 1 }, { -1, 0.5f }, { -1, -0.5f }, { -0.3f, -1 } };
            Color bc = c;
            if (e->state == 1) {
                float bl = fmodf(e->stateT * 12, 1) < 0.5f ? 1 : 0.35f;
                Vector2 nrm; float dist = fminf(Raycast(e->pos, e->aimDir, &nrm), 700);
                Vector2 end = Vector2Add(e->pos, Vector2Scale(e->aimDir, dist));
                QLine(e->pos, end, r * 2, ColA(c, 0.10f * bl)); QLine(e->pos, end, 2, ColA(c, 0.6f * bl));
                bc = ColLerp(c, WHITE, 0.5f * bl);
            }
            NeonPoly(body, 6, e->pos, e->angle, r, bc, 1);
            // front armour arc
            for (int k = 0; k < 8; k++) {
                float a0 = e->angle - 1.05f + k * 2.1f / 8, a1 = a0 + 2.1f / 8;
                Vector2 p0 = Vector2Add(e->pos, VAng(a0, r + 10)), p1 = Vector2Add(e->pos, VAng(a1, r + 10));
                QLine(p0, p1, 12, ColA(WHITE, 0.15f)); QLine(p0, p1, 5, ColLerp(c, WHITE, 0.6f));
            }
            QDiscV(Vector2Add(e->pos, VAng(e->angle + PI, r * 0.55f)), 7, C_GOLD);   // weak back
        } break;
        case E_TWIN: {
            Enemy *o = e->link >= 0 ? &W.en[e->link] : NULL;
            bool paired = o && o->active && o->type == E_TWIN && o->link == (int)(e - W.en);
            if (paired && e < o && o->spawnT <= 0) {
                if (TwinBeamOn()) {
                    QLine(e->pos, o->pos, 26, ColA(c, 0.15f)); QLine(e->pos, o->pos, 9, ColA(c, 0.75f)); QLine(e->pos, o->pos, 3, WHITE);
                } else if (TwinBeamWarn()) {
                    QLine(e->pos, o->pos, 2, ColA(c, fmodf(W.time * 10, 1) < 0.5f ? 0.8f : 0.2f));
                } else QLine(e->pos, o->pos, 1.5f, ColA(c, 0.15f));
            }
            Color tc = paired ? c : ColLerp(c, (Color){ 255, 40, 40, 255 }, 0.5f + 0.5f * sinf(e->t * 10));
            Vector2 tri[3]; for (int k = 0; k < 3; k++) tri[k] = VAng(k * 2 * PI / 3, 1);
            NeonPoly(tri, 3, e->pos, e->angle, r, tc, 1);
            NeonPoly(tri, 3, e->pos, -e->angle + PI, r * 0.7f, tc, 0.7f);
            QDiscV(e->pos, r * 0.22f, WHITE);
        } break;
        case E_HIVE: {
            Glow(e->pos, r * 4, ColA(c, 0.3f));
            Vector2 hex[6]; for (int k = 0; k < 6; k++) hex[k] = VAng(k * PI / 3, 1);
            NeonPoly(hex, 6, e->pos, e->angle, r, c, 1);
            for (int k = 0; k < 6; k++) NeonPoly(hex, 6, Vector2Add(e->pos, VAng(e->angle + k * PI / 3 + PI / 6, r * 0.5f)), e->angle, r * 0.22f, ColA(c, 0.7f), 0.6f);
            QDiscV(e->pos, r * 0.18f, ColLerp(c, WHITE, 0.5f + 0.5f * sinf(e->t * 6)));
        } break;
        case E_BOSS: {
            float pulse = 1 + 0.04f * sinf(e->t * 4);
            Glow(e->pos, r * 5, ColA(c, 0.35f));
            Vector2 oct[8]; for (int k = 0; k < 8; k++) oct[k] = VAng(k * PI / 4, 1);
            NeonPoly(oct, 8, e->pos, e->angle, r * pulse, c, 1);
            Vector2 tri[3]; for (int k = 0; k < 3; k++) tri[k] = VAng(k * 2 * PI / 3, 1);
            NeonPoly(tri, 3, e->pos, -e->angle * 2, r * 0.62f, ColLerp(c, WHITE, 0.3f), 0.9f);
            NeonPoly(tri, 3, e->pos, e->angle * 3 + PI, r * 0.36f, WHITE, 0.7f);
            QDiscV(e->pos, r * 0.16f, ColLerp(c, WHITE, 0.6f + 0.4f * sinf(e->t * 9)));
            // shield: three arcs with gaps you shoot through
            float sr = r + 20;
            for (int s = 0; s < 3; s++) {
                float a0 = e->shield + s * 2 * PI / 3, a1 = a0 + (2 * PI / 3) * 0.68f;
                int segs = 10;
                for (int k = 0; k < segs; k++) {
                    float t0 = a0 + (a1 - a0) * k / segs, t1 = a0 + (a1 - a0) * (k + 1) / segs;
                    Vector2 p0 = Vector2Add(e->pos, VAng(t0, sr)), p1 = Vector2Add(e->pos, VAng(t1, sr));
                    QLine(p0, p1, 14, ColA(c, 0.18f)); QLine(p0, p1, 4, c); QLine(p0, p1, 1.5f, WHITE);
                }
            }
            if (e->state == 3 && e->stateT > 0) {
                float blink = fmodf(e->stateT * 10, 1) < 0.5f ? 1 : 0.3f;
                Vector2 nrm; float dist = Raycast(e->pos, e->aimDir, &nrm);
                QLine(e->pos, Vector2Add(e->pos, Vector2Scale(e->aimDir, dist)), r * 2, ColA(c, 0.12f * blink));
            }
        } break;
        case E_DRIFTER: {
            Vector2 d[4] = { { 0, -1 }, { 0.75f, 0 }, { 0, 1 }, { -0.75f, 0 } };
            NeonPoly(d, 4, e->pos, e->angle, r, c, 1);
            NeonPoly(d, 4, e->pos, e->angle, r * 0.45f, c, 0.7f);
        } break;
        case E_SEEKER: {
            Vector2 sq[4] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };
            NeonPoly(sq, 4, e->pos, e->angle, r * 0.8f, c, 1);
            NeonPoly(sq, 4, e->pos, -e->angle + PI / 4, r * 0.5f, c, 0.8f);
        } break;
        case E_DODGER: {
            Vector2 sq[4] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };
            NeonPoly(sq, 4, e->pos, e->angle * 0.3f, r * 0.85f, c, 1);
            Vector2 cr[4] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };
            float cs = cosf(e->angle), sn = sinf(e->angle);
            for (int k = 0; k < 4; k += 2) {
                Vector2 a = { cr[k].x * cs - cr[k].y * sn, cr[k].x * sn + cr[k].y * cs };
                Vector2 b = { cr[k + 1].x * cs - cr[k + 1].y * sn, cr[k + 1].x * sn + cr[k + 1].y * cs };
                QLine(Vector2Add(e->pos, Vector2Scale(a, r * 0.8f)), Vector2Add(e->pos, Vector2Scale(b, r * 0.8f)), 2.5f, c);
            }
        } break;
        case E_SPLITTER: case E_MINI: {
            Vector2 hex[6]; for (int k = 0; k < 6; k++) hex[k] = VAng(k * PI / 3, 1);
            NeonPoly(hex, 6, e->pos, e->angle, r, c, 1);
            if (e->type == E_SPLITTER) {
                Vector2 tri[3]; for (int k = 0; k < 3; k++) tri[k] = VAng(k * 2 * PI / 3, 1);
                NeonPoly(tri, 3, e->pos, -e->angle * 2, r * 0.55f, c, 0.8f);
            }
        } break;
        case E_GUNNER: {
            Vector2 tri[3] = { { 1.2f, 0 }, { -0.8f, -0.9f }, { -0.8f, 0.9f } };
            NeonPoly(tri, 3, e->pos, e->angle, r, c, 1);
            NeonPoly(tri, 3, e->pos, e->angle, r * 0.45f, WHITE, 0.6f + 0.4f * (e->fireCD < 0.4f ? 1 : 0));
        } break;
        case E_WELL: {
            float grow = 1 + e->t * 0.03f;
            float danger = e->t > 11 ? (fmodf(e->t * 8, 1) < 0.5f ? 1 : 0.4f) : 1;
            Glow(e->pos, r * 9 * grow, ColA(c, 0.25f * danger));
            for (int k = 0; k < 3; k++) {
                float rr = r * grow * (1.3f + fmodf(e->t * 0.8f + k * 0.33f, 1.0f) * 2.2f);
                NeonCircle(e->pos, rr, c, 0.6f * (1 - (rr / (r * grow) - 1.3f) / 2.2f), 32);
            }
            NeonCircle(e->pos, r * grow, ColLerp(c, WHITE, 0.4f), danger, 36);
            QDiscV(e->pos, r * grow * 0.85f, (Color){ 0, 0, 0, 255 });
            float hpk = e->hp / e->maxHp;
            for (int k = 0; k < 24; k++) if (k < hpk * 24) {
                float a = e->angle + k * 2 * PI / 24;
                QLine(Vector2Add(e->pos, VAng(a, r * grow + 8)), Vector2Add(e->pos, VAng(a + 0.15f, r * grow + 8)), 3, c);
            }
        } break;
    }
}

static void DrawBullets(void) {
    for (int i = 0; i < MAX_BULLETS; i++) {
        Bullet *b = &W.bullets[i];
        if (!b->active) continue;
        Vector2 dir = Vector2Normalize(b->vel);
        if (b->kind == BK_ENEMY) {
            float s = 1 + 0.25f * sinf(b->age * 25);
            Glow(b->pos, 60 * s, ColA(b->col, 0.6f));
            NeonCircle(b->pos, b->radius * s, b->col, 1, 10);
            continue;
        }
        if (b->kind == BK_MISSILE) {
            Vector2 tri[3] = { { 14, 0 }, { -8, -7 }, { -8, 7 } };
            Glow(b->pos, 70, ColA(b->col, 0.5f));
            NeonPoly(tri, 3, b->pos, atan2f(dir.y, dir.x), 1, b->col, 1);
            continue;
        }
        Vector2 tail = Vector2Subtract(b->pos, Vector2Scale(b->vel, 0.022f));
        Glow(b->pos, 54, ColA(b->col, 0.55f));
        QLine(tail, b->pos, b->radius * 1.6f, ColA(b->col, 0.85f));
        QLine(Vector2Lerp(tail, b->pos, 0.4f), b->pos, b->radius * 0.6f, WHITE);
    }
}

static void DrawPlayer(Player *p) {
    if (!p->active || !p->alive) return;
    float blink = 1;
    if (p->invuln > 0 && p->spawnT <= 0) blink = fmodf(A.t * 16, 1) < 0.5f ? 0.35f : 1;
    // trail
    for (int i = 0; i < TRAIL_LEN - 1; i++) {
        int a = (p->trailHead - i + TRAIL_LEN) % TRAIL_LEN, b = (p->trailHead - i - 1 + TRAIL_LEN) % TRAIL_LEN;
        float k = 1 - (float)i / TRAIL_LEN;
        QLine(p->trail[a], p->trail[b], 10 * k + 1, ColA(p->col, 0.45f * k * blink));
    }
    float scale = 1.25f + p->spawnT * 2.5f;
    Glow(p->pos, 150, ColA(p->col, 0.45f * blink));
    Color c = ColLerp(p->col, WHITE, p->hitFlash);
    if (p->dashT > 0) c = ColLerp(c, WHITE, 0.5f);
    NeonPoly(SHIP_PTS, 4, p->pos, p->angle, scale, c, blink * (1 - p->spawnT));
    Glow(Vector2Add(p->pos, VAng(p->angle, 2)), 26, ColA(WHITE, 0.8f * blink));
    // aim reticle
    Vector2 r0 = Vector2Add(p->pos, Vector2Scale(p->aimDir, 46)), r1 = Vector2Add(p->pos, Vector2Scale(p->aimDir, 64));
    QLine(r0, r1, 3, ColA(p->col, 0.5f * blink));
    // weapon timer ring
    if (p->weapon != W_BLASTER) {
        float k = Clamp(p->weaponT / 12.0f, 0, 1);
        int segs = (int)(32 * k);
        Color wc = PU_COL[p->weapon == W_SPREAD ? PU_SPREAD : p->weapon == W_RAPID ? PU_RAPID : p->weapon == W_RAIL ? PU_RAIL : PU_HOMING];
        for (int s = 0; s < segs; s++) {
            float a = -PI / 2 + s * 2 * PI / 32;
            QLine(Vector2Add(p->pos, VAng(a, 40)), Vector2Add(p->pos, VAng(a + 2 * PI / 32 * 0.7f, 40)), 3, ColA(wc, 0.8f));
        }
    }
    if (p->shieldT > 0) {
        float sb = p->shieldT < 2 ? (fmodf(p->shieldT * 8, 1) < 0.5f ? 0.3f : 1) : 1;
        NeonCircle(p->pos, 34 + sinf(A.t * 8) * 2, PU_COL[PU_SHIELD], 0.8f * sb, 28);
        Glow(p->pos, 110, ColA(PU_COL[PU_SHIELD], 0.25f * sb));
    }
    // dash ready pip
    if (p->dashCD <= 0) Glow(Vector2Subtract(p->pos, Vector2Scale(p->aimDir, 22)), 16, ColA(WHITE, 0.6f));
}

static Camera2D WorldCamera(void) {
    float rs = A.renderScale;
    float sh = W.trauma * W.trauma;
    float sx = (sinf(A.t * 53.1f) + sinf(A.t * 31.7f) * 0.6f) * 28 * sh;
    float sy = (sinf(A.t * 47.3f + 1) + sinf(A.t * 27.9f) * 0.6f) * 28 * sh;
    Vector2 center = V2(VW * 0.5f, VH * 0.5f);
    Vector2 focus = Vector2Lerp(center, W.camFocus, W.camFocusW * 0.6f);
    float zoom = 1 + (W.camZoom - 1) * W.camFocusW + W.zoomPunch;
    Camera2D cam = { 0 };
    cam.target = focus;
    cam.offset = V2(VW * rs * 0.5f + sx * rs, VH * rs * 0.5f + sy * rs);
    cam.zoom = rs * zoom;
    cam.rotation = sh * sinf(A.t * 23) * 1.5f;
    return cam;
}

static void WorldDraw(void) {
    Color gb = ColLerp(C_GRID, W.accent, 0.25f);
    GridDraw(gb, 1);
    DrawWalls();
    BeginBlendMode(BLEND_ADDITIVE);
    DrawWallEdges();
    DrawWell();
    DrawPowerUps();
    for (int i = 0; i < MAX_ENEMIES; i++) if (W.en[i].active) DrawEnemy(&W.en[i]);
    DrawBullets();
    FxDraw();
    DrawTether();
    DrawDowned(&W.pl[0]);
    DrawDowned(&W.pl[1]);
    DrawPlayer(&W.pl[0]);
    DrawPlayer(&W.pl[1]);
    EndBlendMode();
    DrawPowerUpLetters();
    DrawDownedText(&W.pl[0]);
    DrawDownedText(&W.pl[1]);
    FxDrawTexts();
}

//------------------------------------------------------------------ HUD
static const char *PlayerName(int i) { return i == 0 ? "CYAN" : "MAGENTA"; }

static void HpBar(float x, float y, float w, float h, Player *p, bool right) {
    DrawRectangleRec((Rectangle){ x, y, w, h }, (Color){ 20, 20, 40, 220 });
    float k = Clamp(p->hp / p->maxHp, 0, 1), kd = Clamp(p->dispHp / p->maxHp, 0, 1);
    float hw = w - 4;
    if (right) {
        DrawRectangleRec((Rectangle){ x + 2 + hw * (1 - kd), y + 2, hw * kd, h - 4 }, ColA(WHITE, 0.8f));
        DrawRectangleRec((Rectangle){ x + 2 + hw * (1 - k), y + 2, hw * k, h - 4 }, p->hp < 3 ? ColLerp(p->col, C_RED, 0.5f + 0.5f * sinf(A.t * 12)) : p->col);
    } else {
        DrawRectangleRec((Rectangle){ x + 2, y + 2, hw * kd, h - 4 }, ColA(WHITE, 0.8f));
        DrawRectangleRec((Rectangle){ x + 2, y + 2, hw * k, h - 4 }, p->hp < 3 ? ColLerp(p->col, C_RED, 0.5f + 0.5f * sinf(A.t * 12)) : p->col);
    }
    for (int i = 1; i < 10; i++) DrawRectangleRec((Rectangle){ x + 2 + hw * i / 10.0f - 1, y + 2, 2, h - 4 }, (Color){ 4, 4, 14, 200 });
    DrawRectangleLinesEx((Rectangle){ x, y, w, h }, 2, ColA(p->col, 0.8f));
}

static void WeaponTag(float x, float y, Player *p, bool right) {
    char buf[48];
    if (p->weapon == W_BLASTER) snprintf(buf, sizeof(buf), "BLASTER");
    else snprintf(buf, sizeof(buf), "%s  %.0f", WEAPON_NAMES[p->weapon], ceilf(p->weaponT));
    Color wc = p->weapon == W_BLASTER ? C_DIM : PU_COL[p->weapon == W_SPREAD ? PU_SPREAD : p->weapon == W_RAPID ? PU_RAPID : p->weapon == W_RAIL ? PU_RAIL : PU_HOMING];
    Txt(fUI, buf, x, y, 30, wc, right ? 2 : 0);
    if (p->shieldT > 0) Txt(fUI, "SHIELD", right ? x - TxtW(fUI, buf, 30) - 24 : x + TxtW(fUI, buf, 30) + 24, y, 30, PU_COL[PU_SHIELD], right ? 2 : 0);
}

static void DrawHudVersus(void) {
    for (int k = 0; k < 2; k++) {
        Player *p = &W.pl[k];
        bool right = k == 1;
        float x = right ? VW - 60 : 60;
        char name[32]; snprintf(name, sizeof(name), "%s%s", PlayerName(k), p->cpu ? "  CPU" : "");
        Txt(fUI, name, x, 30, 40, p->col, right ? 2 : 0);
        // round pips
        float nx = right ? x - TxtW(fUI, name, 40) - 30 : x + TxtW(fUI, name, 40) + 30;
        for (int r = 0; r < W.firstTo; r++) {
            float px = right ? nx - r * 30 : nx + r * 30;
            Vector2 dm[4] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };
            if (r < p->roundWins) { PolyLine(dm, 4, V2(px, 32), 0, 11, 3, p->col, true); QDiscV(V2(px, 32), 6, p->col); }
            else PolyLine(dm, 4, V2(px, 32), 0, 11, 2, ColA(C_DIM, 0.5f), true);
        }
        HpBar(right ? VW - 60 - 620 : 60, 56, 620, 22, p, right);
        WeaponTag(right ? VW - 60 : 60, 96, p, right);
    }
    char buf[32];
    if (W.attract) snprintf(buf, sizeof(buf), "DEMO");
    else snprintf(buf, sizeof(buf), "ROUND %d", W.round);
    TxtC(fUI, buf, VW / 2, 34, 36, C_DIM);
    int secs = (int)W.roundTime;
    if (W.stormInset > 0) TxtC(fUI, "SUDDEN DEATH", VW / 2, 78, 38, ColA(C_RED, 0.6f + 0.4f * sinf(A.t * 10)));
    else { snprintf(buf, sizeof(buf), "%d:%02d", secs / 60, secs % 60); TxtC(fUI, buf, VW / 2, 78, 40, WHITE); }
}


static long BestScore(void) { return HST[W.pl[1].active ? 0 : 1][0].score; }

static void DrawHudCoop(void) {
    int bars = 0;
    for (int b = 0; b < MAX_ENEMIES && bars < 3; b++) {
        Enemy *e = &W.en[b];
        if (!e->active || !(IsBoss(e->type) || IsMiniBoss(e->type)) || e->spawnT > 0) continue;
        bool boss = IsBoss(e->type);
        float k = Clamp(e->hp / e->maxHp, 0, 1);
        float w = boss ? 900 : 560, x = VW / 2 - w / 2 + (boss ? 0 : 170), y = AT + 26 + bars * 34;
        Color bc = E_COL[e->type];
        QLine(V2(x, y), V2(x + w, y), boss ? 14 : 10, ColA(bc, 0.18f));
        QLine(V2(x, y), V2(x + w * k, y), boss ? 10 : 7, ColLerp(bc, WHITE, e->hitFlash * 0.6f));
        QLine(V2(x, y), V2(x + w * k, y), boss ? 3 : 2, WHITE);
        Txt(fUI, BigName(e->type), x - 24, y - 15, boss ? 30 : 24, ColA(bc, 0.9f), 2);
        if (e->type == E_HYDRA && e->state == 0) Txt(fUI, "KILL THE PODS", x + w + 20, y - 13, 24, ColA(C_GOLD, 0.8f), 0);
        bars++;
    }

    char buf[64];
    snprintf(buf, sizeof(buf), "%ld", W.score);
    TxtC(fBig, buf, VW / 2, 46, 76, WHITE);
    snprintf(buf, sizeof(buf), "WAVE %d      HI %ld", W.wave, (long)fmax(BestScore(), W.score));
    TxtC(fUI, buf, VW / 2, 96, 30, C_DIM);
    // multiplier
    snprintf(buf, sizeof(buf), "x%d", W.mult);
    Txt(fBig, buf, 60, 46, 70, C_GOLD, 0);
    float need = 8 + W.mult * 4;
    float k = W.mult >= 10 ? 1 : W.multKills / need;
    DrawRectangleRec((Rectangle){ 60, 86, 200, 8 }, (Color){ 30, 30, 50, 255 });
    DrawRectangleRec((Rectangle){ 60, 86, 200 * k, 8 }, C_GOLD);
    // ships
    Txt(fUI, "SHIPS", 330, 40, 28, C_DIM, 0);
    for (int i = 0; i < W.lives && i < 10; i++) PolyLine(SHIP_PTS, 4, V2(345 + i * 38, 80), -PI / 2, 0.8f, 2.5f, C_GREEN, true);
    // players: health pips + weapon / state
    for (int kk = 0; kk < 2; kk++) {
        Player *p = &W.pl[kk];
        if (!p->active) continue;
        float y = kk == 0 ? 40 : 84;
        snprintf(buf, sizeof(buf), "%s%s", PlayerName(kk), p->cpu ? " CPU" : "");
        Txt(fUI, buf, VW - 640, y, 30, p->col, 0);
        if (W.pl[1].active) Txt(fUI, TextFormat("%ld", p->score), VW - 664, y, 30, WHITE, 2);
        float px = VW - 640 + TxtW(fUI, buf, 30) + 22;
        for (int h = 0; h < (int)p->maxHp; h++) {
            Rectangle pip = { px + h * 26, y - 9, 20, 18 };
            bool full = h < (int)ceilf(p->hp) && (p->alive);
            Color pc = full ? (p->hp <= 1 ? ColLerp(p->col, C_RED, 0.5f + 0.5f * sinf(A.t * 12)) : p->col) : (Color){ 40, 40, 60, 255 };
            DrawRectangleRec(pip, pc);
            if (full && h == (int)p->hp && p->healT > 0) DrawRectangleRec((Rectangle){ pip.x, pip.y, pip.width * p->healT / 2.5f, pip.height }, C_GREEN);
            else if (!full && h == (int)p->hp && p->healT > 0 && p->alive) DrawRectangleRec((Rectangle){ pip.x, pip.y, pip.width * p->healT / 2.5f, pip.height }, ColA(C_GREEN, 0.8f));
        }
        if (p->downed) Txt(fUI, TextFormat("DOWN  %.0f", ceilf(p->downT)), VW - 60, y, 30, ColA(C_RED, 0.6f + 0.4f * sinf(A.t * 10)), 2);
        else if (!p->alive && p->respawnT > 0) Txt(fUI, "LAUNCHING", VW - 60, y, 30, C_DIM, 2);
        else if (!p->alive) Txt(fUI, "OUT", VW - 60, y, 30, C_RED, 2);
        else WeaponTag(VW - 60, y, p, true);
    }

}

static void BigCenter(const char *s, float y, float size, Color c, float scale, float alpha) {
    Font f = fTitle;
    float sz = size * scale;
    TxtC(f, s, VW / 2 - 4, y, sz, ColA(C_P2, 0.55f * alpha));
    TxtC(f, s, VW / 2 + 4, y, sz, ColA(C_P1, 0.55f * alpha));
    TxtC(f, s, VW / 2, y, sz, ColA(c, alpha));
}

static void DrawPhaseOverlay(void) {
    char buf[64];
    if (W.mode == MODE_VS) {
        if (W.phase == PH_COUNTDOWN) {
            snprintf(buf, sizeof(buf), "ROUND %d  -  %s", W.round, ARENA_NAMES[W.arena]);
            TxtC(fUI, buf, VW / 2, ACY - 180, 48, W.accent);
            int n = 3 - (int)W.phaseT; float f = fmodf(W.phaseT, 1);
            snprintf(buf, sizeof(buf), "%d", n < 1 ? 1 : n);
            BigCenter(buf, ACY, 150, WHITE, 1.6f - f * 0.6f, 1 - f * 0.6f);
        } else if (W.phase == PH_FIGHT && W.roundTime < 0.8f) {
            float f = W.roundTime / 0.8f;
            BigCenter("FIGHT", ACY, 150, WHITE, 1 + f * 0.4f, 1 - f);
        } else if (W.phase == PH_ROUNDEND && W.phaseT > 0.7f) {
            float a = Clamp((W.phaseT - 0.7f) * 3, 0, 1);
            Player *w = &W.pl[W.lastWinner];
            snprintf(buf, sizeof(buf), "%s SCORES", PlayerName(W.lastWinner));
            TxtC(fTitle, buf, VW / 2, ACY - 40, 90, ColA(w->col, a));
            snprintf(buf, sizeof(buf), "%d  -  %d", W.pl[0].roundWins, W.pl[1].roundWins);
            TxtC(fBig, buf, VW / 2, ACY + 60, 90, ColA(WHITE, a));
        }
    } else {
        if (W.phase == PH_WAVEINTRO) {
            float a = W.phaseT < 0.3f ? W.phaseT / 0.3f : (W.phaseT > 1.4f ? (1.8f - W.phaseT) / 0.4f : 1);
            snprintf(buf, sizeof(buf), "WAVE %d", W.wave);
            BigCenter(buf, ACY - 70, 140, WHITE, 1, a);
            TxtC(fUI, CoopMapName(W.map), VW / 2, ACY + 30, 52, ColA(W.accentTarget, a));
            const char *sub = NULL;
            bool two = W.pl[1].active;
            if (BossWave(W.wave)) {
                int bt = BossForWave(W.wave);
                sub = bt == E_BOSS ? "BOSS: THE OVERMIND - SHOOT THROUGH THE GAPS" : bt == E_WARDEN ? "BOSS: THE WARDEN - DODGE THE SWEEPING BEAMS" : "BOSS: THE HYDRA - KILL THE PODS TO EXPOSE THE CORE";
            }
            else if (MiniWave(W.wave)) {
                int mt = MiniForWave(W.wave);
                sub = mt == E_BRUTE ? "MINI BOSS: BRUTE - ARMOURED FRONT, HIT IT FROM BEHIND" : mt == E_TWIN ? "MINI BOSS: TWINS - DON'T CROSS THE BEAM" : "MINI BOSS: HIVE - KILL IT BEFORE IT SWARMS YOU";
            }
            else if (W.wave == 5) sub = "SWARM, PLUS CHARGERS - WATCH FOR THE FLASH, THEN MOVE";
            else if (W.wave % 5 == 0) sub = "SWARM INCOMING";
            else if (W.wave == 8) sub = "NEW: SNIPERS - GET OUT OF THE RED LINE";
            else if (W.wave == 2) sub = "NEW: DODGERS - THEY SIDESTEP YOUR SHOTS";
            else if (W.wave == 3) sub = "NEW: SPLITTERS - BREAK INTO THREE";
            else if (W.wave == 4) sub = "NEW: GUNNERS - THEY SHOOT BACK";
            else if (W.wave == 6) sub = "NEW: SINGULARITIES - KILL THEM BEFORE THEY OVERLOAD";
            else if (W.map == CM_SHIFTING) sub = "THE WALLS ARE MOVING";
            else if (W.map == CM_ZONE) sub = "THE ZONE CLOSES IN - KILL FAST";
            else if (W.wave == 1) sub = two ? "STAY CLOSE - YOUR TETHER HEALS YOU BOTH" : "GRAB GREEN REPAIRS TO HEAL";
            if (sub) TxtC(fUI, sub, VW / 2, ACY + 100, 42, ColA(C_GOLD, a));
        } else if (W.phase == PH_WAVECLEAR) {
            float a = Clamp(W.phaseT * 3, 0, 1);
            BigCenter("WAVE CLEAR", ACY - 40, 110, C_GREEN, 1, a);
        }
    }
}
