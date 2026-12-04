// NEON CLASH - menus, screens, pause, results, name entry, save data

#define SAVE_FILE "neonclash.cfg"

static void SaveData(void) {
    FILE *f = fopen(SAVE_FILE, "w");
    if (!f) return;
    fprintf(f, "settings2 %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n", S.musicVol, S.sfxVol, S.shake, S.bloom, S.scale,
            S.scanlines, S.showFps, S.rumble, S.firstTo, S.p2Mode, S.arenaSel, S.coopP2, S.music,
            S.hkP2, S.hkFirstTo, S.hkPucks, S.hkWell, S.hkPowerups, S.boP2);
    fprintf(f, "vs %d %d %d %d\n", VSS.matches, VSS.winsP1, VSS.winsP2, VSS.bestStreak);
    fprintf(f, "hk %d %d %d %d\n", HKS.matches, HKS.winsP1, HKS.winsP2, HKS.bestStreak);
    for (int i = 0; i < NUM_HISCORES; i++) fprintf(f, "hs %s %d %d %d\n", HS[i].name, HS[i].score, HS[i].wave, HS[i].players);
    for (int i = 0; i < NUM_HISCORES; i++) fprintf(f, "hsb %s %d %d %d\n", HSB[i].name, HSB[i].score, HSB[i].wave, HSB[i].players);
    fclose(f);
}

static void DefaultScores(void) {
    const char *names[NUM_HISCORES] = { "NEO", "CLV", "PIX", "RAY", "SDL", "ARM", "GPU", "BAT" };
    for (int i = 0; i < NUM_HISCORES; i++) {
        snprintf(HS[i].name, 4, "%s", names[i]); HS[i].score = 60000 - i * 7000; HS[i].wave = 10 - i; HS[i].players = 2;
        snprintf(HSB[i].name, 4, "%s", names[NUM_HISCORES - 1 - i]); HSB[i].score = 40000 - i * 4500; HSB[i].wave = 8 - i; HSB[i].players = 1;
    }
}

static void LoadData(void) {
    DefaultScores();
    FILE *f = fopen(SAVE_FILE, "r");
    if (!f) return;
    char line[256]; int hi = 0, hib = 0;
    while (fgets(line, sizeof(line), f)) {
        Settings t = S;
        char nm[8] = { 0 }; int sc, wv, pl;
        if (sscanf(line, "settings2 %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d", &t.musicVol, &t.sfxVol, &t.shake, &t.bloom, &t.scale,
                   &t.scanlines, &t.showFps, &t.rumble, &t.firstTo, &t.p2Mode, &t.arenaSel, &t.coopP2, &t.music,
                   &t.hkP2, &t.hkFirstTo, &t.hkPucks, &t.hkWell, &t.hkPowerups, &t.boP2) == 19) S = t;
        else if (sscanf(line, "settings %d %d %d %d %d %d %d %d %d %d %d %d", &t.musicVol, &t.sfxVol, &t.shake, &t.bloom, &t.scale,
                        &t.scanlines, &t.showFps, &t.rumble, &t.firstTo, &t.p2Mode, &t.arenaSel, &t.coopP2) == 12) {
            int map[3] = { 0, 3, 4 };      // v1.0 scale 100/75/50 -> v1.1 AUTO/75/50 (AUTO starts at 100%)
            t.scale = map[(int)Clamp(t.scale, 0, 2)];
            S = t;
        }
        else if (sscanf(line, "vs %d %d %d %d", &VSS.matches, &VSS.winsP1, &VSS.winsP2, &VSS.bestStreak) == 4) {}
        else if (sscanf(line, "hk %d %d %d %d", &HKS.matches, &HKS.winsP1, &HKS.winsP2, &HKS.bestStreak) == 4) {}
        else if (hib < NUM_HISCORES && sscanf(line, "hsb %3s %d %d %d", nm, &sc, &wv, &pl) == 4) { snprintf(HSB[hib].name, 4, "%s", nm); HSB[hib].score = sc; HSB[hib].wave = wv; HSB[hib].players = pl; hib++; }
        else if (hi < NUM_HISCORES) {
            pl = 2;
            int got = sscanf(line, "hs %3s %d %d %d", nm, &sc, &wv, &pl);
            if (got >= 3) { snprintf(HS[hi].name, 4, "%s", nm); HS[hi].score = sc; HS[hi].wave = wv; HS[hi].players = pl; hi++; }
        }
    }
    fclose(f);
    S.musicVol = (int)Clamp(S.musicVol, 0, 10); S.sfxVol = (int)Clamp(S.sfxVol, 0, 10);
    S.shake = (int)Clamp(S.shake, 0, 2); S.bloom = (int)Clamp(S.bloom, 0, 2); S.scale = (int)Clamp(S.scale, 0, 4);
    S.firstTo = (int)Clamp(S.firstTo, 0, 2); S.p2Mode = (int)Clamp(S.p2Mode, 0, 3);
    S.arenaSel = (int)Clamp(S.arenaSel, 0, NUM_ARENAS); S.coopP2 = (int)Clamp(S.coopP2, 0, 2);
    S.music = (int)Clamp(S.music, 0, NUM_TRACKS + 2);
    S.hkP2 = (int)Clamp(S.hkP2, 0, 3); S.hkFirstTo = (int)Clamp(S.hkFirstTo, 0, 2); S.hkPucks = (int)Clamp(S.hkPucks, 0, 2);
    S.hkWell = S.hkWell ? 1 : 0; S.hkPowerups = S.hkPowerups ? 1 : 0; S.boP2 = (int)Clamp(S.boP2, 0, 2);
}

static HiScore *Table(int t) { return t == 1 ? HSB : HS; }

static int HiScoreRank(int table, long score) {
    HiScore *T = Table(table);
    for (int i = 0; i < NUM_HISCORES; i++) if (score > T[i].score) return i;
    return -1;
}

static void InsertHiScore(int table, const char *name, long score, int wave, int players) {
    HiScore *T = Table(table);
    int r = HiScoreRank(table, score);
    if (r < 0) return;
    for (int i = NUM_HISCORES - 1; i > r; i--) T[i] = T[i - 1];
    snprintf(T[r].name, 4, "%s", name); T[r].score = (int)score; T[r].wave = wave; T[r].players = players;
    SaveData();
}

static void ShowMsg(const char *s) { snprintf(A.msg, sizeof(A.msg), "%s", s); A.msgT = 2.5f; }

//------------------------------------------------------------------ widgets
static void Panel(Rectangle r, Color c) {
    DrawRectangleRec(r, (Color){ 6, 6, 20, 225 });
    BeginBlendMode(BLEND_ADDITIVE);
    DrawNeonRect(r, c, 0.9f);
    EndBlendMode();
}

static void MenuItem(const char *label, const char *value, float x, float y, float w, bool sel, Color accent) {
    float h = 60;
    if (sel) {
        float pulse = 0.6f + 0.4f * sinf(A.t * 6);
        DrawRectangleRec((Rectangle){ x - w / 2, y - h / 2, w, h }, ColA(accent, 0.12f));
        BeginBlendMode(BLEND_ADDITIVE);
        DrawRectangleRec((Rectangle){ x - w / 2, y - h / 2, 6, h }, ColA(accent, pulse));
        DrawRectangleRec((Rectangle){ x + w / 2 - 6, y - h / 2, 6, h }, ColA(accent, pulse));
        EndBlendMode();
    }
    Color tc = sel ? WHITE : ColA(C_DIM, 0.9f);
    if (value) {
        Txt(fUI, label, x - w / 2 + 40, y, 44, tc, 0);
        char vb[64]; snprintf(vb, sizeof(vb), sel ? "<  %s  >" : "%s", value);
        Txt(fUI, vb, x + w / 2 - 40, y, 44, sel ? accent : tc, 2);
    } else TxtC(fUI, label, x, y, sel ? 52 : 46, tc);
}

static int MenuNav(int sel, int count) {
    if (AnyNav(0)) { sel = (sel + count - 1) % count; PlaySfx(SFX_MOVE, 0.5f, 1); }
    if (AnyNav(1)) { sel = (sel + 1) % count; PlaySfx(SFX_MOVE, 0.5f, 1); }
    return sel;
}

static int LeftRight(void) {
    int d = 0;
    if (AnyNav(2)) d = -1;
    if (AnyNav(3)) d = 1;
    if (d) PlaySfx(SFX_MOVE, 0.5f, 1.2f);
    return d;
}

static void GoState(int st) { A.prevState = A.state; A.state = st; A.sel = 0; A.menuAnim = 0; A.page = 0; }

static void Dim(float a) { DrawRectangle(0, 0, VW, VH, ColA((Color){ 2, 2, 8, 255 }, a)); }

static void DrawLogo(float y, float scale) {
    float s = 170 * scale;
    float wob = sinf(A.t * 1.3f) * 3;
    TxtC(fTitle, "NEON", VW / 2 - 6 + wob, y, s, ColA(C_P2, 0.7f));
    TxtC(fTitle, "NEON", VW / 2 + 6 - wob, y, s, ColA(C_P1, 0.7f));
    TxtC(fTitle, "NEON", VW / 2, y, s, WHITE);
    TxtC(fTitle, "CLASH", VW / 2 - 6 - wob, y + s * 0.95f, s, ColA(C_P1, 0.7f));
    TxtC(fTitle, "CLASH", VW / 2 + 6 + wob, y + s * 0.95f, s, ColA(C_P2, 0.85f));
    TxtC(fTitle, "CLASH", VW / 2, y + s * 0.95f, s, ColLerp(C_P2, WHITE, 0.55f));
}

static void Footer(const char *s) { TxtC(fUI, s, VW / 2, VH - 46, 30, ColA(C_DIM, 0.8f)); }

static void PageDots(int n, int cur, float y, Color c) {
    for (int i = 0; i < n; i++) {
        float x = VW / 2 + (i - (n - 1) * 0.5f) * 36;
        if (i == cur) QDiscV(V2(x, y), 9, c); else DrawRectangleLinesEx((Rectangle){ x - 8, y - 8, 16, 16 }, 2, ColA(C_DIM, 0.6f));
    }
}

static void DeviceLine(float x, float y, int slot, bool cpu, Color c, const char *who) {
    char buf[96];
    int dev = DeviceForPlayer(slot);
    if (cpu) snprintf(buf, sizeof(buf), "%s:  CPU", who);
    else if (dev < 0) snprintf(buf, sizeof(buf), "%s:  NO CONTROLLER - CPU WILL PLAY", who);
    else snprintf(buf, sizeof(buf), "%s:  %s", who, pads[dev].name);
    TxtC(fUI, buf, x, y, 32, c);
}

//------------------------------------------------------------------ attract (title background)
static void StartAttract(int m) {
    A.attractMode = m % 3; A.attractT = 0;
    if (A.attractMode == 0) StartVersus(true, -1, 3, true, 1);
    else if (A.attractMode == 1) StartHockey(true, 2, 5, 1 + rand() % 2, rand() % 2, true);
    else StartBreakout(true, 1);
}

//------------------------------------------------------------------ title
static const char *TITLE_ITEMS[] = { "PLAY", "HOW TO PLAY", "HIGH SCORES", "JUKEBOX", "SETTINGS", "EXIT GAME" };
#define TITLE_N 6

static void TitleUpdate(void) {
    A.sel = MenuNav(A.sel, TITLE_N);
    if (AnyConfirm() || AnyPressed(BTN_START)) {
        PlaySfx(SFX_SELECT, 0.6f, 1);
        switch (A.sel) {
            case 0: GoState(ST_GAMES); A.sel = 0; break;
            case 1: GoState(ST_HOWTO); break;
            case 2: GoState(ST_SCORES); break;
            case 3: GoState(ST_JUKEBOX); A.jukeSel = 0; break;
            case 4: GoState(ST_SETTINGS); break;
            case 5: A.quit = true; break;
        }
    }
}

static void TitleDraw(void) {
    Dim(0.45f);
    DrawLogo(190, 1.0f);
    TxtC(fUI, "NEON ARCADE FOR TWO", VW / 2, 460, 40, ColA(C_GOLD, 0.9f));
    for (int i = 0; i < TITLE_N; i++) MenuItem(TITLE_ITEMS[i], NULL, VW / 2, 560 + i * 72, 620, A.sel == i, i == 0 ? C_P1 : C_P2);
    char buf[128]; int np = CountPads();
    snprintf(buf, sizeof(buf), "%d CONTROLLER%s CONNECTED      HOLD SELECT + START TO EXIT      v%s", np, np == 1 ? "" : "S", GAME_VERSION);
    Footer(buf);
}

//------------------------------------------------------------------ game picker
static const char *GAME_NAMES[4] = { "SHOOTER", "SHOOTER", "AIR HOCKEY", "BREAKOUT" };
static const char *GAME_SUBS[4] = { "VERSUS", "CO-OP SURVIVAL", "1 OR 2 PLAYERS", "SOLO OR CO-OP" };
static const char *GAME_DESC[4][3] = {
    { "Twin-stick duel.", "Drain their bar, take", "the round. 5 arenas." },
    { "Endless waves together.", "Tether heals, revive", "your partner. New maps." },
    { "Smash the puck past", "their striker. Multi-puck", "and gravity twists." },
    { "Break every brick.", "Chain explosions, lasers,", "multiball. Play together." } };
static const Color GAME_COL[4] = { { 0, 236, 255, 255 }, { 70, 255, 140, 255 }, { 255, 200, 40, 255 }, { 255, 46, 206, 255 } };

static void GameIcon(int g, Vector2 c, float t, Color col) {
    BeginBlendMode(BLEND_ADDITIVE);
    switch (g) {
        case 0:
            NeonPoly(SHIP_PTS, 4, V2(c.x - 90, c.y + sinf(t * 2) * 20), 0, 1.6f, C_P1, 1);
            NeonPoly(SHIP_PTS, 4, V2(c.x + 90, c.y - sinf(t * 2) * 20), PI, 1.6f, C_P2, 1);
            for (int i = 0; i < 3; i++) { float x = c.x - 50 + fmodf(t * 160 + i * 40, 120); Glow(V2(x, c.y), 30, ColA(C_P1, 0.8f)); }
            break;
        case 1: {
            Vector2 a = V2(c.x - 70, c.y + 30), b = V2(c.x + 70, c.y + 30);
            NeonPoly(SHIP_PTS, 4, a, -PI / 2, 1.4f, C_P1, 1); NeonPoly(SHIP_PTS, 4, b, -PI / 2, 1.4f, C_P2, 1);
            QLine(a, b, 3, ColA(C_GREEN, 0.7f + 0.3f * sinf(t * 10)));
            Vector2 sq[4] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };
            for (int i = 0; i < 3; i++) NeonPoly(sq, 4, V2(c.x - 80 + i * 80, c.y - 70 + sinf(t * 3 + i) * 10), t * 3 + i, 14, E_COL[E_SEEKER], 1);
        } break;
        case 2: {
            float px = c.x + sinf(t * 2.2f) * 110;
            NeonCircle(V2(c.x - 130, c.y + sinf(t * 2.2f + 1) * 30), 30, C_P1, 1, 24);
            NeonCircle(V2(c.x + 130, c.y + sinf(t * 2.2f + 2) * 30), 30, C_P2, 1, 24);
            Glow(V2(px, c.y), 80, ColA(WHITE, 0.6f)); NeonCircle(V2(px, c.y), 16, WHITE, 1, 16);
            QLine(V2(c.x, c.y - 80), V2(c.x, c.y + 80), 2, ColA(col, 0.5f));
        } break;
        case 3:
            for (int r = 0; r < 3; r++) for (int i = 0; i < 5; i++) {
                if ((r * 5 + i + (int)(t * 2)) % 7 == 0) continue;
                DrawRectangleLinesEx((Rectangle){ c.x - 150 + i * 60, c.y - 80 + r * 26, 54, 20 }, 2, RowColor(r));
            }
            QLine(V2(c.x - 50 + sinf(t * 2) * 80, c.y + 80), V2(c.x + 50 + sinf(t * 2) * 80, c.y + 80), 10, C_P2);
            Glow(V2(c.x + sinf(t * 3.1f) * 120, c.y + 30 + cosf(t * 2.3f) * 30), 40, ColA(WHITE, 0.8f));
            break;
    }
    EndBlendMode();
}

static void GamesUpdate(void) {
    int d = LeftRight();
    if (AnyNav(0) || AnyNav(1)) { int nd = AnyNav(0) ? -2 : 2; A.gameSel = (A.gameSel + 4 + nd) % 4; PlaySfx(SFX_MOVE, 0.5f, 1); }
    if (d) A.gameSel = (A.gameSel + 4 + d) % 4;
    if (AnyConfirm() || AnyPressed(BTN_START)) {
        PlaySfx(SFX_SELECT, 0.6f, 1);
        int g = A.gameSel;
        if (g == 0) { GoState(ST_VS_SETUP); if (CountPads() >= 2 && S.p2Mode != 0) S.p2Mode = 0; }
        else if (g == 1) GoState(ST_COOP_SETUP);
        else if (g == 2) { GoState(ST_HK_SETUP); if (CountPads() >= 2 && S.hkP2 != 0) S.hkP2 = 0; }
        else GoState(ST_BO_SETUP);
    }
    if (AnyBack()) { PlaySfx(SFX_BACK, 0.6f, 1); GoState(ST_TITLE); }
}

static void GamesDraw(void) {
    Dim(0.55f);
    TxtC(fTitle, "CHOOSE A GAME", VW / 2, 120, 96, WHITE);
    for (int g = 0; g < 4; g++) {
        float x = 120 + g * 430, y = 230;
        bool sel = g == A.gameSel;
        float lift = sel ? -14 + sinf(A.t * 3) * 4 : 0;
        Rectangle r = { x, y + lift, 390, 600 };
        Panel(r, sel ? GAME_COL[g] : ColA(GAME_COL[g], 0.35f));
        if (sel) { BeginBlendMode(BLEND_ADDITIVE); Glow(V2(r.x + r.width / 2, r.y + r.height / 2), 700, ColA(GAME_COL[g], 0.12f)); EndBlendMode(); }
        GameIcon(g, V2(r.x + r.width / 2, r.y + 170), A.t + g, GAME_COL[g]);
        TxtC(fTitle, GAME_NAMES[g], r.x + r.width / 2, r.y + 330, g >= 2 ? 44 : 52, sel ? WHITE : C_DIM);
        TxtC(fUI, GAME_SUBS[g], r.x + r.width / 2, r.y + 385, 36, sel ? GAME_COL[g] : ColA(GAME_COL[g], 0.6f));
        for (int l = 0; l < 3; l++) TxtC(fUI, GAME_DESC[g][l], r.x + r.width / 2, r.y + 450 + l * 40, 30, sel ? C_DIM : ColA(C_DIM, 0.5f));
    }
    Footer("LEFT / RIGHT TO CHOOSE      A TO SELECT      B TO GO BACK");
}

//------------------------------------------------------------------ versus setup
static const char *P2_MODES[] = { "PLAYER 2", "CPU  EASY", "CPU  NORMAL", "CPU  HARD" };
static const char *FIRST_TO[] = { "3 ROUNDS", "5 ROUNDS", "7 ROUNDS" };

static void LaunchVersus(void) {
    int arena = S.arenaSel >= NUM_ARENAS ? -1 : S.arenaSel;
    int ft[3] = { 3, 5, 7 };
    bool cpu = S.p2Mode != 0 || DeviceForPlayer(1) < 0;
    StartVersus(false, arena, ft[S.firstTo], cpu, S.p2Mode == 0 ? 1 : S.p2Mode - 1);
    GoState(ST_PLAY); A.paused = false;
    SaveData();
}

static void VsSetupUpdate(void) {
    A.sel = MenuNav(A.sel, 5);
    int d = LeftRight();
    if (A.sel == 0 && d) S.p2Mode = (S.p2Mode + 4 + d) % 4;
    if (A.sel == 1 && d) S.arenaSel = (S.arenaSel + NUM_ARENAS + 1 + d) % (NUM_ARENAS + 1);
    if (A.sel == 2 && d) S.firstTo = (S.firstTo + 3 + d) % 3;
    if (AnyConfirm() || AnyPressed(BTN_START)) {
        if (A.sel == 4) { PlaySfx(SFX_BACK, 0.6f, 1); GoState(ST_GAMES); return; }
        PlaySfx(SFX_SELECT, 0.6f, 1);
        if (A.sel == 3 || AnyPressed(BTN_START)) LaunchVersus();
        else A.sel = (A.sel + 1) % 5;
    }
    if (AnyBack()) { PlaySfx(SFX_BACK, 0.6f, 1); GoState(ST_GAMES); }
}

static void VsSetupDraw(void) {
    Dim(0.55f);
    TxtC(fTitle, "VERSUS", VW / 2, 150, 110, WHITE);
    Panel((Rectangle){ VW / 2 - 520, 250, 1040, 520 }, C_P1);
    const char *arena = S.arenaSel >= NUM_ARENAS ? "RANDOM" : ARENA_NAMES[S.arenaSel];
    MenuItem("OPPONENT", P2_MODES[S.p2Mode], VW / 2, 330, 920, A.sel == 0, C_P2);
    MenuItem("ARENA", arena, VW / 2, 405, 920, A.sel == 1, C_P2);
    MenuItem("FIRST TO", FIRST_TO[S.firstTo], VW / 2, 480, 920, A.sel == 2, C_P2);
    MenuItem("START MATCH", NULL, VW / 2, 590, 920, A.sel == 3, C_P1);
    MenuItem("BACK", NULL, VW / 2, 665, 920, A.sel == 4, C_P1);
    DeviceLine(VW / 2, 860, 0, false, C_P1, "CYAN");
    DeviceLine(VW / 2, 905, 1, S.p2Mode != 0, C_P2, "MAGENTA");
    Footer("LEFT / RIGHT TO CHANGE      A TO SELECT      START TO FIGHT      B TO GO BACK");
}

//------------------------------------------------------------------ coop setup
static const char *COOP_P2[] = { "PLAYER 2", "CPU WINGMAN", "SOLO" };

static void LaunchCoop(void) {
    bool p2 = S.coopP2 != 2;
    bool cpu = S.coopP2 == 1 || DeviceForPlayer(1) < 0;
    StartCoop(p2, cpu);
    GoState(ST_PLAY); A.paused = false;
    SaveData();
}

static void CoopSetupUpdate(void) {
    A.sel = MenuNav(A.sel, 3);
    int d = LeftRight();
    if (A.sel == 0 && d) S.coopP2 = (S.coopP2 + 3 + d) % 3;
    if (AnyConfirm() || AnyPressed(BTN_START)) {
        if (A.sel == 2) { PlaySfx(SFX_BACK, 0.6f, 1); GoState(ST_GAMES); return; }
        PlaySfx(SFX_SELECT, 0.6f, 1);
        if (A.sel == 1 || AnyPressed(BTN_START)) LaunchCoop(); else A.sel = 1;
    }
    if (AnyBack()) { PlaySfx(SFX_BACK, 0.6f, 1); GoState(ST_GAMES); }
}

static void CoopSetupDraw(void) {
    Dim(0.55f);
    TxtC(fTitle, "CO-OP", VW / 2, 150, 110, WHITE);
    Panel((Rectangle){ VW / 2 - 520, 250, 1040, 380 }, C_GREEN);
    MenuItem("PLAYER 2", COOP_P2[S.coopP2], VW / 2, 340, 920, A.sel == 0, C_GREEN);
    MenuItem("START", NULL, VW / 2, 460, 920, A.sel == 1, C_P1);
    MenuItem("BACK", NULL, VW / 2, 535, 920, A.sel == 2, C_P1);
    TxtC(fUI, "Endless waves, a new map every wave. 5 health each.", VW / 2, 700, 34, C_DIM);
    TxtC(fUI, "Stay close: the tether heals you and zaps enemies. Revive a downed partner.", VW / 2, 745, 34, C_DIM);
    DeviceLine(VW / 2, 840, 0, false, C_P1, "CYAN");
    if (S.coopP2 != 2) DeviceLine(VW / 2, 885, 1, S.coopP2 == 1, C_P2, "MAGENTA");
    Footer("LEFT / RIGHT TO CHANGE      A TO SELECT      B TO GO BACK");
}

//------------------------------------------------------------------ air hockey setup
static const char *HK_FT[] = { "5 GOALS", "7 GOALS", "11 GOALS" };
static const char *HK_PUCKS[] = { "1", "2", "3" };
static const char *OFFON[] = { "OFF", "ON" };

static void LaunchHockey(void) {
    int ft[3] = { 5, 7, 11 };
    StartHockey(false, (S.hkP2 == 0 && DeviceForPlayer(1) < 0) ? 2 : S.hkP2, ft[S.hkFirstTo], S.hkPucks + 1, S.hkWell, S.hkPowerups);
    GoState(ST_PLAY); A.paused = false;
    SaveData();
}

static void HkSetupUpdate(void) {
    A.sel = MenuNav(A.sel, 7);
    int d = LeftRight();
    if (d) switch (A.sel) {
        case 0: S.hkP2 = (S.hkP2 + 4 + d) % 4; break;
        case 1: S.hkFirstTo = (S.hkFirstTo + 3 + d) % 3; break;
        case 2: S.hkPucks = (S.hkPucks + 3 + d) % 3; break;
        case 3: S.hkWell ^= 1; break;
        case 4: S.hkPowerups ^= 1; break;
    }
    if (AnyConfirm() || AnyPressed(BTN_START)) {
        if (A.sel == 6) { PlaySfx(SFX_BACK, 0.6f, 1); GoState(ST_GAMES); return; }
        PlaySfx(SFX_SELECT, 0.6f, 1);
        if (A.sel == 5 || AnyPressed(BTN_START)) LaunchHockey(); else A.sel++;
    }
    if (AnyBack()) { PlaySfx(SFX_BACK, 0.6f, 1); GoState(ST_GAMES); }
}

static void HkSetupDraw(void) {
    Dim(0.55f);
    TxtC(fTitle, "AIR HOCKEY", VW / 2, 140, 100, WHITE);
    Panel((Rectangle){ VW / 2 - 520, 230, 1040, 610 }, C_GOLD);
    MenuItem("OPPONENT", P2_MODES[S.hkP2], VW / 2, 300, 920, A.sel == 0, C_GOLD);
    MenuItem("FIRST TO", HK_FT[S.hkFirstTo], VW / 2, 372, 920, A.sel == 1, C_GOLD);
    MenuItem("PUCKS", HK_PUCKS[S.hkPucks], VW / 2, 444, 920, A.sel == 2, C_GOLD);
    MenuItem("GRAVITY WELL", OFFON[S.hkWell], VW / 2, 516, 920, A.sel == 3, C_GOLD);
    MenuItem("POWER-UPS", OFFON[S.hkPowerups], VW / 2, 588, 920, A.sel == 4, C_GOLD);
    MenuItem("START MATCH", NULL, VW / 2, 690, 920, A.sel == 5, C_P1);
    MenuItem("BACK", NULL, VW / 2, 765, 920, A.sel == 6, C_P1);
    DeviceLine(VW / 2, 900, 0, false, C_P1, "CYAN");
    DeviceLine(VW / 2, 945, 1, S.hkP2 != 0, C_P2, "MAGENTA");
    Footer("LEFT STICK MOVES YOUR STRIKER      A / TRIGGERS: POWER SMASH");
}

//------------------------------------------------------------------ breakout setup
static const char *BO_P2[] = { "PLAYER 2", "CPU PARTNER", "SOLO" };

static void LaunchBreakout(void) {
    int mode = S.boP2;
    if (mode == 0 && DeviceForPlayer(1) < 0) mode = 1;
    StartBreakout(false, mode);
    GoState(ST_PLAY); A.paused = false;
    SaveData();
}

static void BoSetupUpdate(void) {
    A.sel = MenuNav(A.sel, 3);
    int d = LeftRight();
    if (A.sel == 0 && d) S.boP2 = (S.boP2 + 3 + d) % 3;
    if (AnyConfirm() || AnyPressed(BTN_START)) {
        if (A.sel == 2) { PlaySfx(SFX_BACK, 0.6f, 1); GoState(ST_GAMES); return; }
        PlaySfx(SFX_SELECT, 0.6f, 1);
        if (A.sel == 1 || AnyPressed(BTN_START)) LaunchBreakout(); else A.sel = 1;
    }
    if (AnyBack()) { PlaySfx(SFX_BACK, 0.6f, 1); GoState(ST_GAMES); }
}

static void BoSetupDraw(void) {
    Dim(0.55f);
    TxtC(fTitle, "BREAKOUT", VW / 2, 150, 110, WHITE);
    Panel((Rectangle){ VW / 2 - 520, 250, 1040, 380 }, C_P2);
    MenuItem("PLAYER 2", BO_P2[S.boP2], VW / 2, 340, 920, A.sel == 0, C_P2);
    MenuItem("START", NULL, VW / 2, 460, 920, A.sel == 1, C_P1);
    MenuItem("BACK", NULL, VW / 2, 535, 920, A.sel == 2, C_P1);
    TxtC(fUI, "Endless generated levels. Shared lives in co-op.", VW / 2, 700, 34, C_DIM);
    TxtC(fUI, "Hit the ball while moving to put spin on it. A launches, dash to save a ball.", VW / 2, 745, 34, C_DIM);
    DeviceLine(VW / 2, 840, 0, false, C_P1, "CYAN");
    if (S.boP2 != 2) DeviceLine(VW / 2, 885, 1, S.boP2 == 1, C_P2, "MAGENTA");
    Footer("LEFT / RIGHT TO CHANGE      A TO SELECT      B TO GO BACK");
}

//------------------------------------------------------------------ settings
static const char *OFFLOWFULL[] = { "OFF", "LOW", "FULL" };
static const char *BLOOMQ[] = { "OFF", "LOW", "HIGH" };
static const char *SCALES[] = { "AUTO", "100%", "85%", "75%", "50%" };
#define SET_N 10

static const char *MusicName(int m) {
    if (m == 0) return "AUTO";
    if (m <= NUM_TRACKS) return SONGS[m - 1].name;
    if (m == NUM_TRACKS + 1) return "SHUFFLE";
    return "MY MUSIC";
}

static void SettingsUpdate(void) {
    A.sel = MenuNav(A.sel, SET_N);
    int d = LeftRight();
    if (d) {
        switch (A.sel) {
            case 0:
                S.music = (S.music + NUM_TRACKS + 3 + d) % (NUM_TRACKS + 3);
                if (S.music == NUM_TRACKS + 2 && MyMusicCount() == 0) ShowMsg("NO OGG / MP3 FILES IN NeonClash/music");
                break;
            case 1: S.musicVol = (int)Clamp(S.musicVol + d, 0, 10); break;
            case 2: S.sfxVol = (int)Clamp(S.sfxVol + d, 0, 10); PlaySfx(SFX_SHOOT, 0.5f, 1); break;
            case 3: S.shake = (S.shake + 3 + d) % 3; Shake(0.6f); break;
            case 4: S.bloom = (S.bloom + 3 + d) % 3; break;
            case 5: S.scale = (S.scale + 5 + d) % 5; if (S.scale == 0) A.autoScale = 1.0f; MakeTargets(); break;
            case 6: S.scanlines ^= 1; break;
            case 7: S.rumble ^= 1; if (S.rumble) Rumble(DeviceForPlayer(0), 0.6f, 0.6f, 200); break;
            case 8: S.showFps ^= 1; break;
        }
    }
    if ((AnyConfirm() && A.sel == SET_N - 1) || AnyBack()) { PlaySfx(SFX_BACK, 0.6f, 1); SaveData(); GoState(ST_TITLE); A.sel = 4; }
}

static void SettingsDraw(void) {
    Dim(0.6f);
    TxtC(fTitle, "SETTINGS", VW / 2, 110, 96, WHITE);
    Panel((Rectangle){ VW / 2 - 540, 180, 1080, 790 }, C_P2);
    char mv[16], sv[16], sc[24];
    snprintf(mv, sizeof(mv), "%d", S.musicVol); snprintf(sv, sizeof(sv), "%d", S.sfxVol);
    if (S.scale == 0) snprintf(sc, sizeof(sc), "AUTO (%d%%)", (int)(A.renderScale * 100 + 0.5f)); else snprintf(sc, sizeof(sc), "%s", SCALES[S.scale]);
    const char *vals[SET_N] = { MusicName(S.music), mv, sv, OFFLOWFULL[S.shake], BLOOMQ[S.bloom], sc, OFFON[S.scanlines], OFFON[S.rumble], OFFON[S.showFps], NULL };
    const char *labels[SET_N] = { "MUSIC", "MUSIC VOLUME", "EFFECTS VOLUME", "SCREEN SHAKE", "BLOOM", "RENDER SCALE", "SCANLINES", "RUMBLE", "SHOW FPS", "BACK" };
    for (int i = 0; i < SET_N; i++) MenuItem(labels[i], vals[i], VW / 2, 240 + i * 72, 960, A.sel == i, C_P2);
    if (A.sel == 0 && S.music == NUM_TRACKS + 2) Footer(MyMusicCount() ? TextFormat("%d TRACKS FOUND IN NeonClash/music", MyMusicCount()) : "PUT OGG OR MP3 FILES IN NeonClash/music TO USE THIS");
    else if (A.sel == 5) Footer("AUTO DROPS THE RESOLUTION A NOTCH IF THE GAME CAN'T HOLD 60 FPS");
    else Footer("LEFT / RIGHT TO CHANGE      B TO SAVE AND GO BACK");
}

//------------------------------------------------------------------ high scores (paged)
static int scoreHighlight = -1;

static void ScoresUpdate(void) {
    int d = LeftRight();
    if (d) { A.page = (A.page + 3 + d) % 3; scoreHighlight = -1; }
    if (AnyConfirm() || AnyBack() || AnyPressed(BTN_START)) { PlaySfx(SFX_BACK, 0.6f, 1); scoreHighlight = -1; GoState(ST_TITLE); A.sel = 2; }
}

static void ScoreTable(HiScore *T, const char *unit, Color accent, int hl) {
    for (int i = 0; i < NUM_HISCORES; i++) {
        float y = 330 + i * 56;
        bool h = i == hl && fmodf(A.t * 4, 1) < 0.7f;
        Color c = h ? accent : (i == 0 ? WHITE : C_DIM);
        char buf[32];
        snprintf(buf, sizeof(buf), "%d.", i + 1); Txt(fUI, buf, VW / 2 - 440, y, 44, c, 0);
        Txt(fUI, T[i].name, VW / 2 - 330, y, 44, c, 0);
        snprintf(buf, sizeof(buf), "%d", T[i].score); Txt(fUI, buf, VW / 2 + 140, y, 44, c, 2);
        snprintf(buf, sizeof(buf), "%s %d", unit, T[i].wave); Txt(fUI, buf, VW / 2 + 330, y, 40, c, 2);
        Txt(fUI, T[i].players == 1 ? "1P" : "2P", VW / 2 + 440, y, 36, ColA(c, 0.8f), 2);
    }
}

static void ScoresDraw(void) {
    Dim(0.6f);
    TxtC(fTitle, "HIGH SCORES", VW / 2, 120, 100, WHITE);
    Color pc[3] = { C_GREEN, C_P2, C_GOLD };
    Panel((Rectangle){ VW / 2 - 560, 210, 1120, 640 }, pc[A.page]);
    const char *titles[3] = { "SHOOTER CO-OP", "BREAKOUT", "VERSUS RECORDS" };
    TxtC(fUI, TextFormat("<   %s   >", titles[A.page]), VW / 2, 260, 42, pc[A.page]);
    if (A.page == 0) ScoreTable(HS, "WAVE", C_GOLD, scoreHighlight);
    else if (A.page == 1) ScoreTable(HSB, "LVL", C_GOLD, scoreHighlight);
    else {
        TxtC(fUI, "SHOOTER VERSUS", VW / 2, 360, 40, WHITE);
        TxtC(fUI, TextFormat("%d MATCHES", VSS.matches), VW / 2, 410, 34, C_DIM);
        TxtC(fBig, TextFormat("%d", VSS.winsP1), VW / 2 - 200, 470, 80, C_P1);
        TxtC(fBig, TextFormat("%d", VSS.winsP2), VW / 2 + 200, 470, 80, C_P2);
        TxtC(fUI, "WINS", VW / 2, 470, 32, C_DIM);
        TxtC(fUI, "AIR HOCKEY", VW / 2, 600, 40, WHITE);
        TxtC(fUI, TextFormat("%d MATCHES", HKS.matches), VW / 2, 650, 34, C_DIM);
        TxtC(fBig, TextFormat("%d", HKS.winsP1), VW / 2 - 200, 710, 80, C_P1);
        TxtC(fBig, TextFormat("%d", HKS.winsP2), VW / 2 + 200, 710, 80, C_P2);
        TxtC(fUI, "WINS", VW / 2, 710, 32, C_DIM);
    }
    PageDots(3, A.page, 890, pc[A.page]);
    Footer("LEFT / RIGHT FOR MORE      A TO GO BACK");
}

//------------------------------------------------------------------ how to play (paged)
static void HowToUpdate(void) {
    int d = LeftRight();
    if (d) A.page = (A.page + 4 + d) % 4;
    if (AnyConfirm() || AnyBack() || AnyPressed(BTN_START)) { PlaySfx(SFX_BACK, 0.6f, 1); GoState(ST_TITLE); A.sel = 1; }
}

static void ControlList(const char *(*ctl)[2], int n, float x, float y) {
    for (int i = 0; i < n; i++) {
        Txt(fUI, ctl[i][0], x, y + i * 62, 34, WHITE, 0);
        Txt(fUI, ctl[i][1], x + 290, y + i * 62, 30, C_DIM, 0);
    }
}

static void HowToDraw(void) {
    Dim(0.65f);
    const char *titles[4] = { "SHOOTER", "SHOOTER CO-OP", "AIR HOCKEY", "BREAKOUT" };
    TxtC(fTitle, "HOW TO PLAY", VW / 2, 100, 90, WHITE);
    TxtC(fUI, TextFormat("<   %s   >", titles[A.page]), VW / 2, 180, 44, GAME_COL[A.page]);
    Panel((Rectangle){ 120, 220, 820, 720 }, GAME_COL[A.page]);
    Panel((Rectangle){ 980, 220, 820, 720 }, C_P2);
    TxtC(fUI, "CONTROLS", 530, 265, 40, GAME_COL[A.page]);
    if (A.page <= 1) {
        const char *ctl[][2] = { { "LEFT STICK", "Move" }, { "RIGHT STICK", "Aim and fire" }, { "RT / RB", "Fire where you're facing" },
                                 { "A / LB / LT", "Dash - untouchable mid-dash" }, { "START", "Pause" }, { "SELECT + START", "Hold to quit to Batocera" } };
        ControlList(ctl, 6, 170, 330);
        if (A.page == 0) {
            TxtC(fUI, "Drain their bar to take the round.", 530, 760, 30, C_DIM);
            TxtC(fUI, "Shots bounce once off walls.", 530, 800, 30, C_DIM);
            TxtC(fUI, "After 45 seconds the zone closes in.", 530, 840, 30, C_DIM);
        } else {
            TxtC(fUI, "5 health each. Getting hit drops your multiplier.", 530, 740, 28, C_DIM);
            TxtC(fUI, "Stay within tether range: it heals you both", 530, 778, 28, C_DIM);
            TxtC(fUI, "and zaps enemies that fly through it.", 530, 812, 28, C_DIM);
            TxtC(fUI, "Downed? Your partner holds near you to revive.", 530, 850, 28, C_DIM);
            TxtC(fUI, "Spare ships relaunch you if nobody gets there.", 530, 884, 28, C_DIM);
        }
        TxtC(fUI, "POWER-UPS", 1390, 265, 40, C_P2);
        const char *desc[PU_COUNT] = { "Five-way shotgun burst", "Bullet hose, low damage", "Piercing beam, bounces twice",
                                       "Homing missile pairs", "Absorbs one hit", "Clears the screen (co-op)", "Heals 2 (co-op drops)" };
        BeginBlendMode(BLEND_ADDITIVE);
        for (int i = 0; i < PU_COUNT; i++) { Vector2 hex[6]; for (int k = 0; k < 6; k++) hex[k] = VAng(k * PI / 3, 24); NeonPoly(hex, 6, V2(1050, 340 + i * 84), A.t + i, 1, PU_COL[i], 1); }
        EndBlendMode();
        for (int i = 0; i < PU_COUNT; i++) {
            TxtC(fUI, PU_LETTER[i], 1050, 342 + i * 84, 28, WHITE);
            Txt(fUI, PU_NAMES[i], 1100, 326 + i * 84, 34, PU_COL[i], 0);
            Txt(fUI, desc[i], 1100, 358 + i * 84, 26, C_DIM, 0);
        }
    } else if (A.page == 2) {
        const char *ctl[][2] = { { "LEFT STICK", "Move your striker" }, { "A / LB / LT", "Power smash (dash)" }, { "RT / RB", "Power smash too" },
                                 { "START", "Pause" }, { "SELECT + START", "Hold to quit to Batocera" } };
        ControlList(ctl, 5, 170, 330);
        TxtC(fUI, "Stay in your half. The puck takes your speed,", 530, 700, 28, C_DIM);
        TxtC(fUI, "so swing through it for a hard shot.", 530, 736, 28, C_DIM);
        TxtC(fUI, "Twists in setup: multi-puck, a gravity well", 530, 790, 28, C_DIM);
        TxtC(fUI, "that curves the puck, and power-ups.", 530, 826, 28, C_DIM);
        TxtC(fUI, "POWER-UPS", 1390, 265, 40, C_P2);
        const char *desc[HKP_COUNT] = { "Your striker grows for 10s", "Their goal opens up for 10s", "The puck flickers out of sight", "An extra puck joins in" };
        BeginBlendMode(BLEND_ADDITIVE);
        for (int i = 0; i < HKP_COUNT; i++) { Vector2 hex[6]; for (int k = 0; k < 6; k++) hex[k] = VAng(k * PI / 3, 24); NeonPoly(hex, 6, V2(1050, 360 + i * 110), A.t + i, 1, HKP_COL[i], 1); }
        EndBlendMode();
        for (int i = 0; i < HKP_COUNT; i++) {
            TxtC(fUI, HKP_LETTER[i], 1050, 362 + i * 110, 28, WHITE);
            Txt(fUI, HKP_NAME[i], 1100, 344 + i * 110, 34, HKP_COL[i], 0);
            Txt(fUI, desc[i], 1100, 378 + i * 110, 26, C_DIM, 0);
        }
        TxtC(fUI, "Hit the puck through a power-up to claim it.", 1390, 820, 28, C_DIM);
    } else {
        const char *ctl[][2] = { { "LEFT STICK", "Move your paddle" }, { "A", "Launch the ball" }, { "A / LB / LT", "Dash (while moving)" },
                                 { "RT / RB", "Fire lasers" }, { "START", "Pause" }, { "SELECT + START", "Hold to quit to Batocera" } };
        ControlList(ctl, 6, 170, 330);
        TxtC(fUI, "Moving as you hit puts spin on the ball.", 530, 740, 28, C_DIM);
        TxtC(fUI, "Chain bricks without touching your paddle", 530, 780, 28, C_DIM);
        TxtC(fUI, "for a combo multiplier. Red X bricks explode.", 530, 814, 28, C_DIM);
        TxtC(fUI, "Grey steel never breaks.", 530, 852, 28, C_DIM);
        TxtC(fUI, "CAPSULES", 1390, 265, 40, C_P2);
        const char *desc[BC_COUNT] = { "Every ball splits into three", "Bigger paddle", "Fire with RT", "Ball slows down",
                                       "Smashes straight through", "Ball sticks, aim and fire", "One more life", "Avoid this one" };
        for (int i = 0; i < BC_COUNT; i++) {
            float y = 330 + i * 72;
            BeginBlendMode(BLEND_ADDITIVE);
            DrawRectangleLinesEx((Rectangle){ 1020, y - 12, 60, 24 }, 3, BC_COL[i]);
            EndBlendMode();
            TxtC(fUI, BC_LETTER[i], 1050, y, 24, WHITE);
            Txt(fUI, BC_NAME[i], 1110, y - 12, 30, BC_COL[i], 0);
            Txt(fUI, desc[i], 1110, y + 16, 24, C_DIM, 0);
        }
    }
    PageDots(4, A.page, 975, GAME_COL[A.page]);
    Footer("LEFT / RIGHT FOR OTHER GAMES      A TO GO BACK");
}

//------------------------------------------------------------------ jukebox
static void JukeboxUpdate(void) {
    if (AnyNav(0)) { A.jukeSel = (A.jukeSel + NUM_TRACKS - 1) % NUM_TRACKS; PlaySfx(SFX_MOVE, 0.4f, 1); }
    if (AnyNav(1)) { A.jukeSel = (A.jukeSel + 1) % NUM_TRACKS; PlaySfx(SFX_MOVE, 0.4f, 1); }
    int d = LeftRight();
    if (d) A.musicIntensity = Clamp(A.musicIntensity + d, 0, 2);
    if (AnyConfirm()) { S.music = A.jukeSel + 1; SaveData(); ShowMsg(TextFormat("%s SET AS YOUR MUSIC", SONGS[A.jukeSel].name)); PlaySfx(SFX_SELECT, 0.5f, 1); }
    if (AnyPressed(BTN_Y)) { S.music = 0; SaveData(); ShowMsg("MUSIC SET TO AUTO"); }
    if (AnyBack() || AnyPressed(BTN_START)) { PlaySfx(SFX_BACK, 0.6f, 1); GoState(ST_TITLE); A.sel = 3; }
}

static float jukeBars[24];
static void JukeboxDraw(void) {
    Dim(0.6f);
    TxtC(fTitle, "JUKEBOX", VW / 2, 110, 96, WHITE);
    Panel((Rectangle){ 160, 200, 760, 720 }, C_P1);
    Panel((Rectangle){ 1000, 200, 760, 720 }, C_P2);
    for (int i = 0; i < NUM_TRACKS; i++) {
        bool sel = i == A.jukeSel;
        MenuItem(SONGS[i].name, TextFormat("%d BPM", (int)SONGS[i].bpm), 540, 270 + i * 78, 700, sel, C_P1);
        if (S.music == i + 1) Txt(fUI, "*", 205, 270 + i * 78, 40, C_GOLD, 0);
    }
    // visualiser from the live synth envelopes
    const char *lbl[6] = { "KICK", "SNARE", "HATS", "BASS", "ARP", "LEAD" };
    Color vc[6] = { C_P2, C_GOLD, C_DIM, C_P1, C_GREEN, (Color){ 255, 120, 40, 255 } };
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < 6; i++) {
        float target = Clamp(musLevel[i], 0, 1);
        jukeBars[i] = fmaxf(target, jukeBars[i] - GetFrameTime() * 2.5f);
        float h = 380 * jukeBars[i];
        float x = 1080 + i * 108;
        DrawRectangleRec((Rectangle){ x, 720 - h, 70, h }, ColA(vc[i], 0.85f));
        Glow(V2(x + 35, 720 - h), 120, ColA(vc[i], 0.4f * jukeBars[i]));
    }
    EndBlendMode();
    for (int i = 0; i < 6; i++) TxtC(fUI, lbl[i], 1115 + i * 108, 750, 24, vc[i]);
    TxtC(fUI, "NOW PLAYING", 1380, 260, 34, C_DIM);
    TxtC(fTitle, SONGS[A.jukeSel].name, 1380, 310, 46, WHITE);
    const char *lv[3] = { "CHILL", "PLAY", "INTENSE" };
    TxtC(fUI, TextFormat("<  INTENSITY: %s  >", lv[(int)(A.musicIntensity + 0.5f)]), 1380, 820, 34, C_P2);
    TxtC(fUI, TextFormat("SETTING: %s", MusicName(S.music)), 1380, 870, 30, C_DIM);
    Footer("UP / DOWN TO LISTEN      LEFT / RIGHT INTENSITY      A: ALWAYS PLAY THIS      Y: AUTO      B: BACK");
}

//------------------------------------------------------------------ play: pause / results
static const char *PAUSE_ITEMS[] = { "RESUME", "RESTART", "MAIN MENU", "EXIT GAME" };

static void ToTitle(void) {
    StartAttract(A.attractMode + 1);
    GoState(ST_TITLE); A.paused = false;
}

static void Restart(void) {
    if (W.mode == MODE_VS) LaunchVersus();
    else if (W.mode == MODE_COOP) LaunchCoop();
    else if (W.mode == MODE_HOCKEY) LaunchHockey();
    else LaunchBreakout();
}

static bool GameEnded(void) {
    switch (W.mode) {
        case MODE_VS: case MODE_HOCKEY: return W.phase == PH_MATCHEND && W.phaseT > 1.2f;
        case MODE_COOP: return W.phase == PH_GAMEOVER && W.phaseT > 2.5f;
        case MODE_BREAKOUT: return W.phase == PH_GAMEOVER && W.phaseT > 2.2f;
    }
    return false;
}

static long EndScore(void) { return W.mode == MODE_BREAKOUT ? BO.score : W.score; }

static void PlayUpdate(void) {
    if (A.paused) {
        A.pauseSel = MenuNav(A.pauseSel, 4);
        if (AnyPressed(BTN_START) || AnyBack()) { A.paused = false; PlaySfx(SFX_BACK, 0.5f, 1); return; }
        if (AnyConfirm()) {
            PlaySfx(SFX_SELECT, 0.6f, 1);
            switch (A.pauseSel) {
                case 0: A.paused = false; break;
                case 1: Restart(); break;
                case 2: ToTitle(); break;
                case 3: A.quit = true; break;
            }
        }
        return;
    }
    if (GameEnded()) {
        bool scored = W.mode == MODE_COOP || W.mode == MODE_BREAKOUT;
        int table = W.mode == MODE_BREAKOUT ? 1 : 0;
        bool *newHi = W.mode == MODE_BREAKOUT ? &BO.newHi : &W.newHi;
        if (scored && !*newHi && HiScoreRank(table, EndScore()) >= 0) {
            *newHi = true;
            memcpy(A.name, "AAA", 4); A.namePos = 0; A.nameTable = table;
            GoState(ST_NAME);
            return;
        }
        A.endSel = MenuNav(A.endSel, 2);
        if (AnyConfirm() || AnyPressed(BTN_START)) {
            PlaySfx(SFX_SELECT, 0.6f, 1);
            if (A.endSel == 0) Restart(); else ToTitle();
        }
        return;
    }
    if (AnyPressed(BTN_START)) { A.paused = true; A.pauseSel = 0; PlaySfx(SFX_SELECT, 0.5f, 0.8f); }
}

static void StatRow(const char *label, const char *a, const char *b, float y) {
    TxtC(fUI, label, VW / 2, y, 34, C_DIM);
    TxtC(fUI, a, VW / 2 - 330, y, 40, C_P1);
    TxtC(fUI, b, VW / 2 + 330, y, 40, C_P2);
}

static void WinnerBanner(int winner) {
    float a = Clamp(W.phaseT * 2, 0, 1);
    Dim(0.55f * a);
    Player *w = &W.pl[winner];
    char buf[64];
    snprintf(buf, sizeof(buf), "%s WINS", PlayerName(winner));
    float pop = 1 + fmaxf(0, 0.5f - W.phaseT) * 0.8f;
    TxtC(fTitle, buf, VW / 2 - 5, 200, 130 * pop, ColA(C_P2, 0.5f * a));
    TxtC(fTitle, buf, VW / 2 + 5, 200, 130 * pop, ColA(C_P1, 0.5f * a));
    TxtC(fTitle, buf, VW / 2, 200, 130 * pop, ColA(ColLerp(w->col, WHITE, 0.4f), a));
}

static void EndMenu(const char *again, Color c, float y) {
    MenuItem(again, NULL, VW / 2, y, 600, A.endSel == 0, c);
    MenuItem("MAIN MENU", NULL, VW / 2, y + 80, 600, A.endSel == 1, c);
}

static void PlayDrawOverlay(void) {
    char s1[32], s2[32], buf[64];
    if (W.mode == MODE_VS && W.phase == PH_MATCHEND) {
        WinnerBanner(W.lastWinner);
        Player *w = &W.pl[W.lastWinner];
        if (W.phaseT > 0.6f) {
            Panel((Rectangle){ VW / 2 - 560, 320, 1120, 420 }, w->col);
            snprintf(s1, 32, "%d", W.pl[0].roundWins); snprintf(s2, 32, "%d", W.pl[1].roundWins); StatRow("ROUNDS", s1, s2, 380);
            for (int k = 0; k < 2; k++) snprintf(k ? s2 : s1, 32, "%d%%", W.pl[k].shots ? (int)(100.0f * W.pl[k].hits / W.pl[k].shots) : 0);
            StatRow("ACCURACY", s1, s2, 450);
            snprintf(s1, 32, "%.0f", W.pl[0].dmgDealt * 10); snprintf(s2, 32, "%.0f", W.pl[1].dmgDealt * 10); StatRow("DAMAGE", s1, s2, 520);
            snprintf(s1, 32, "%d", W.pl[0].dashes); snprintf(s2, 32, "%d", W.pl[1].dashes); StatRow("DASHES", s1, s2, 590);
            snprintf(s1, 32, "%d", W.pl[0].pickups); snprintf(s2, 32, "%d", W.pl[1].pickups); StatRow("POWER-UPS", s1, s2, 660);
        }
        if (W.phaseT > 1.2f && !W.attract) EndMenu("REMATCH", w->col, 820);
    }
    if (W.mode == MODE_HOCKEY && W.phase == PH_MATCHEND) {
        WinnerBanner(W.lastWinner);
        Player *w = &W.pl[W.lastWinner];
        if (W.phaseT > 0.6f) {
            Panel((Rectangle){ VW / 2 - 560, 320, 1120, 360 }, w->col);
            snprintf(s1, 32, "%d", HK.score[0]); snprintf(s2, 32, "%d", HK.score[1]); StatRow("GOALS", s1, s2, 380);
            snprintf(s1, 32, "%d", HK.hits[0]); snprintf(s2, 32, "%d", HK.hits[1]); StatRow("PUCK HITS", s1, s2, 450);
            snprintf(s1, 32, "%d KM/H", (int)(HK.topSpeed[0] * 0.09f)); snprintf(s2, 32, "%d KM/H", (int)(HK.topSpeed[1] * 0.09f)); StatRow("HARDEST SHOT", s1, s2, 520);
            snprintf(s1, 32, "%d", W.pl[0].dashes); snprintf(s2, 32, "%d", W.pl[1].dashes); StatRow("SMASHES", s1, s2, 590);
        }
        if (W.phaseT > 1.2f && !W.attract) EndMenu("REMATCH", w->col, 780);
    }
    if ((W.mode == MODE_COOP || W.mode == MODE_BREAKOUT) && W.phase == PH_GAMEOVER) {
        float a = Clamp(W.phaseT, 0, 1);
        Dim(0.55f * a);
        BigCenter("GAME OVER", 260, 130, C_RED, 1, a);
        snprintf(buf, sizeof(buf), "%ld", EndScore());
        TxtC(fBig, buf, VW / 2, 430, 110, ColA(WHITE, a));
        if (W.mode == MODE_COOP) snprintf(buf, sizeof(buf), "REACHED WAVE %d", W.wave);
        else snprintf(buf, sizeof(buf), "REACHED LEVEL %d      BEST COMBO %d", BO.level, BO.bestCombo);
        TxtC(fUI, buf, VW / 2, 520, 44, ColA(C_DIM, a));
        bool nh = W.mode == MODE_COOP ? W.newHi : BO.newHi;
        if (nh) TxtC(fUI, "NEW HIGH SCORE", VW / 2, 590, 48, ColA(C_GOLD, a * (0.6f + 0.4f * sinf(A.t * 8))));
        if (GameEnded() && !W.attract) EndMenu("TRY AGAIN", C_GREEN, 720);
    }
    if (A.paused) {
        Dim(0.6f);
        TxtC(fTitle, "PAUSED", VW / 2, 300, 120, WHITE);
        for (int i = 0; i < 4; i++) MenuItem(PAUSE_ITEMS[i], NULL, VW / 2, 470 + i * 80, 560, A.pauseSel == i, C_P1);
    }
}

//------------------------------------------------------------------ name entry
static const char NAME_CHARS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ";

static void NameUpdate(void) {
    int nc = (int)strlen(NAME_CHARS);
    char *c = &A.name[A.namePos];
    int idx = (int)(strchr(NAME_CHARS, *c) ? strchr(NAME_CHARS, *c) - NAME_CHARS : 0);
    if (AnyNav(0)) { idx = (idx + 1) % nc; PlaySfx(SFX_MOVE, 0.5f, 1); }
    if (AnyNav(1)) { idx = (idx + nc - 1) % nc; PlaySfx(SFX_MOVE, 0.5f, 1); }
    *c = NAME_CHARS[idx];
    if (AnyNav(2) && A.namePos > 0) { A.namePos--; PlaySfx(SFX_MOVE, 0.5f, 1.2f); }
    if (AnyNav(3) && A.namePos < 2) { A.namePos++; PlaySfx(SFX_MOVE, 0.5f, 1.2f); }
    if (AnyBack() && A.namePos > 0) { A.namePos--; PlaySfx(SFX_BACK, 0.5f, 1); }
    if (AnyConfirm() || AnyPressed(BTN_START)) {
        if (A.namePos < 2 && !AnyPressed(BTN_START)) { A.namePos++; PlaySfx(SFX_SELECT, 0.5f, 1); }
        else {
            A.name[3] = 0;
            long sc = EndScore();
            int wave = W.mode == MODE_BREAKOUT ? BO.level : W.wave;
            int players = W.pl[1].active ? 2 : 1;
            int table = A.nameTable;
            scoreHighlight = HiScoreRank(table, sc);
            InsertHiScore(table, A.name, sc, wave, players);
            PlaySfx(SFX_LIFE, 0.6f, 1);
            StartAttract(A.attractMode + 1);
            GoState(ST_SCORES); A.page = table;
        }
    }
}

static void NameDraw(void) {
    Dim(0.7f);
    BigCenter("NEW HIGH SCORE", 250, 110, C_GOLD, 1, 1);
    char buf[32]; snprintf(buf, sizeof(buf), "%ld", EndScore());
    TxtC(fBig, buf, VW / 2, 400, 100, WHITE);
    TxtC(fUI, "ENTER YOUR INITIALS", VW / 2, 500, 40, C_DIM);
    for (int i = 0; i < 3; i++) {
        float x = VW / 2 + (i - 1) * 150;
        char ch[2] = { A.name[i], 0 };
        bool sel = i == A.namePos;
        Panel((Rectangle){ x - 60, 560, 120, 150 }, sel ? C_GOLD : C_DIM);
        TxtC(fTitle, ch[0] == ' ' ? "_" : ch, x, 640, 110, sel ? C_GOLD : WHITE);
        if (sel) { TxtC(fUI, "^", x, 545, 40, C_GOLD); TxtC(fUI, "v", x, 730, 40, C_GOLD); }
    }
    Footer("UP / DOWN TO CHANGE LETTER      A TO CONFIRM      START TO SAVE");
}
