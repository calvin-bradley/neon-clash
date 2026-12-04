// NEON CLASH - menus, screens, pause, results, name entry, save data

#define SAVE_FILE "neonclash.cfg"

static void SaveData(void) {
    FILE *f = fopen(SAVE_FILE, "w");
    if (!f) return;
    fprintf(f, "settings %d %d %d %d %d %d %d %d %d %d %d %d\n", S.musicVol, S.sfxVol, S.shake, S.bloom, S.scale,
            S.scanlines, S.showFps, S.rumble, S.firstTo, S.p2Mode, S.arenaSel, S.coopP2);
    fprintf(f, "vs %d %d %d %d\n", VSS.matches, VSS.winsP1, VSS.winsP2, VSS.bestStreak);
    for (int i = 0; i < NUM_HISCORES; i++) fprintf(f, "hs %s %d %d\n", HS[i].name, HS[i].score, HS[i].wave);
    fclose(f);
}

static void DefaultScores(void) {
    const char *names[NUM_HISCORES] = { "NEO", "CLV", "PIX", "RAY", "SDL", "ARM", "GPU", "BAT" };
    for (int i = 0; i < NUM_HISCORES; i++) {
        snprintf(HS[i].name, 4, "%s", names[i]);
        HS[i].score = 60000 - i * 7000; HS[i].wave = 10 - i;
    }
}

static void LoadData(void) {
    DefaultScores();
    FILE *f = fopen(SAVE_FILE, "r");
    if (!f) return;
    char line[256]; int hi = 0;
    while (fgets(line, sizeof(line), f)) {
        Settings t = S;
        if (sscanf(line, "settings %d %d %d %d %d %d %d %d %d %d %d %d", &t.musicVol, &t.sfxVol, &t.shake, &t.bloom, &t.scale,
                   &t.scanlines, &t.showFps, &t.rumble, &t.firstTo, &t.p2Mode, &t.arenaSel, &t.coopP2) == 12) S = t;
        else if (sscanf(line, "vs %d %d %d %d", &VSS.matches, &VSS.winsP1, &VSS.winsP2, &VSS.bestStreak) == 4) {}
        else if (hi < NUM_HISCORES) {
            char nm[8] = { 0 }; int sc, wv;
            if (sscanf(line, "hs %3s %d %d", nm, &sc, &wv) == 3) { snprintf(HS[hi].name, 4, "%s", nm); HS[hi].score = sc; HS[hi].wave = wv; hi++; }
        }
    }
    fclose(f);
    S.musicVol = (int)Clamp(S.musicVol, 0, 10); S.sfxVol = (int)Clamp(S.sfxVol, 0, 10);
    S.shake = (int)Clamp(S.shake, 0, 2); S.bloom = (int)Clamp(S.bloom, 0, 2); S.scale = (int)Clamp(S.scale, 0, 2);
    S.firstTo = (int)Clamp(S.firstTo, 0, 2); S.p2Mode = (int)Clamp(S.p2Mode, 0, 3);
    S.arenaSel = (int)Clamp(S.arenaSel, 0, NUM_ARENAS); S.coopP2 = (int)Clamp(S.coopP2, 0, 2);
}

static int HiScoreRank(long score) {
    for (int i = 0; i < NUM_HISCORES; i++) if (score > HS[i].score) return i;
    return -1;
}

static void InsertHiScore(const char *name, long score, int wave) {
    int r = HiScoreRank(score);
    if (r < 0) return;
    for (int i = NUM_HISCORES - 1; i > r; i--) HS[i] = HS[i - 1];
    snprintf(HS[r].name, 4, "%s", name); HS[r].score = (int)score; HS[r].wave = wave;
    SaveData();
}

//------------------------------------------------------------------ widgets


static void Panel(Rectangle r, Color c) {
    DrawRectangleRec(r, (Color){ 6, 6, 20, 225 });
    BeginBlendMode(BLEND_ADDITIVE);
    DrawNeonRect(r, c, 0.9f);
    EndBlendMode();
}

static void MenuItem(const char *label, const char *value, float x, float y, float w, bool sel, Color accent) {
    float h = 64;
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
        Txt(fUI, label, x - w / 2 + 40, y, 46, tc, 0);
        char vb[64]; snprintf(vb, sizeof(vb), sel ? "<  %s  >" : "%s", value);
        Txt(fUI, vb, x + w / 2 - 40, y, 46, sel ? accent : tc, 2);
    } else TxtC(fUI, label, x, y, sel ? 54 : 48, tc);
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

static void GoState(int st) { A.prevState = A.state; A.state = st; A.sel = 0; A.menuAnim = 0; }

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

//------------------------------------------------------------------ title
static const char *TITLE_ITEMS[] = { "VERSUS", "CO-OP SURVIVAL", "HOW TO PLAY", "HIGH SCORES", "SETTINGS", "EXIT GAME" };
#define TITLE_N 6

static void TitleUpdate(void) {
    A.sel = MenuNav(A.sel, TITLE_N);
    if (AnyConfirm() || AnyPressed(BTN_START)) {
        PlaySfx(SFX_SELECT, 0.6f, 1);
        switch (A.sel) {
            case 0: GoState(ST_VS_SETUP); if (CountPads() >= 2 && S.p2Mode != 0) S.p2Mode = 0; break;
            case 1: GoState(ST_COOP_SETUP); break;
            case 2: GoState(ST_HOWTO); break;
            case 3: GoState(ST_SCORES); break;
            case 4: GoState(ST_SETTINGS); break;
            case 5: A.quit = true; break;
        }
    }
}

static void TitleDraw(void) {
    Dim(0.45f);
    DrawLogo(200, 1.0f);
    TxtC(fUI, "TWO PLAYER ARENA COMBAT", VW / 2, 470, 40, ColA(C_GOLD, 0.9f));
    for (int i = 0; i < TITLE_N; i++) MenuItem(TITLE_ITEMS[i], NULL, VW / 2, 570 + i * 72, 620, A.sel == i, i == 0 ? C_P1 : C_P2);
    char buf[96]; int np = CountPads();
    snprintf(buf, sizeof(buf), "%d CONTROLLER%s CONNECTED      HOLD SELECT + START TO EXIT      v%s", np, np == 1 ? "" : "S", GAME_VERSION);
    Footer(buf);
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
        if (A.sel == 4) { PlaySfx(SFX_BACK, 0.6f, 1); GoState(ST_TITLE); return; }
        PlaySfx(SFX_SELECT, 0.6f, 1);
        if (A.sel == 3 || AnyPressed(BTN_START)) LaunchVersus();
        else A.sel = (A.sel + 1) % 5;
    }
    if (AnyBack()) { PlaySfx(SFX_BACK, 0.6f, 1); GoState(ST_TITLE); A.sel = 0; }
}

static void DeviceLine(float x, float y, int slot, bool cpu, Color c, const char *who) {
    char buf[96];
    int dev = DeviceForPlayer(slot);
    if (cpu) snprintf(buf, sizeof(buf), "%s:  CPU", who);
    else if (dev < 0) snprintf(buf, sizeof(buf), "%s:  NO CONTROLLER - CPU WILL PLAY", who);
    else snprintf(buf, sizeof(buf), "%s:  %s", who, pads[dev].name);
    TxtC(fUI, buf, x, y, 34, c);
}

static void VsSetupDraw(void) {
    Dim(0.55f);
    TxtC(fTitle, "VERSUS", VW / 2, 150, 110, WHITE);
    Rectangle pr = { VW / 2 - 520, 250, 1040, 560 };
    Panel(pr, C_P1);
    const char *arena = S.arenaSel >= NUM_ARENAS ? "RANDOM" : ARENA_NAMES[S.arenaSel];
    MenuItem("OPPONENT", P2_MODES[S.p2Mode], VW / 2, 330, 920, A.sel == 0, C_P2);
    MenuItem("ARENA", arena, VW / 2, 410, 920, A.sel == 1, C_P2);
    MenuItem("FIRST TO", FIRST_TO[S.firstTo], VW / 2, 490, 920, A.sel == 2, C_P2);
    MenuItem("START MATCH", NULL, VW / 2, 600, 920, A.sel == 3, C_P1);
    MenuItem("BACK", NULL, VW / 2, 680, 920, A.sel == 4, C_P1);
    DeviceLine(VW / 2, 880, 0, false, C_P1, "CYAN");
    DeviceLine(VW / 2, 930, 1, S.p2Mode != 0, C_P2, "MAGENTA");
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
        if (A.sel == 2) { PlaySfx(SFX_BACK, 0.6f, 1); GoState(ST_TITLE); A.sel = 1; return; }
        PlaySfx(SFX_SELECT, 0.6f, 1);
        if (A.sel == 1 || AnyPressed(BTN_START)) LaunchCoop(); else A.sel = 1;
    }
    if (AnyBack()) { PlaySfx(SFX_BACK, 0.6f, 1); GoState(ST_TITLE); A.sel = 1; }
}

static void CoopSetupDraw(void) {
    Dim(0.55f);
    TxtC(fTitle, "CO-OP", VW / 2, 150, 110, WHITE);
    Rectangle pr = { VW / 2 - 520, 250, 1040, 420 };
    Panel(pr, C_GREEN);
    MenuItem("PLAYER 2", COOP_P2[S.coopP2], VW / 2, 340, 920, A.sel == 0, C_GREEN);
    MenuItem("START", NULL, VW / 2, 470, 920, A.sel == 1, C_P1);
    MenuItem("BACK", NULL, VW / 2, 550, 920, A.sel == 2, C_P1);
    TxtC(fUI, "Endless waves. Shared ships. One hit kills, so watch each other's backs.", VW / 2, 740, 36, C_DIM);
    DeviceLine(VW / 2, 820, 0, false, C_P1, "CYAN");
    if (S.coopP2 != 2) DeviceLine(VW / 2, 870, 1, S.coopP2 == 1, C_P2, "MAGENTA");
    Footer("LEFT / RIGHT TO CHANGE      A TO SELECT      B TO GO BACK");
}

//------------------------------------------------------------------ settings
static const char *OFFLOWFULL[] = { "OFF", "LOW", "FULL" };
static const char *BLOOMQ[] = { "OFF", "LOW", "HIGH" };
static const char *SCALES[] = { "100%", "75%", "50%" };
static const char *OFFON[] = { "OFF", "ON" };
#define SET_N 9

static void SettingsUpdate(void) {
    A.sel = MenuNav(A.sel, SET_N);
    int d = LeftRight();
    if (d) {
        switch (A.sel) {
            case 0: S.musicVol = (int)Clamp(S.musicVol + d, 0, 10); break;
            case 1: S.sfxVol = (int)Clamp(S.sfxVol + d, 0, 10); PlaySfx(SFX_SHOOT, 0.5f, 1); break;
            case 2: S.shake = (S.shake + 3 + d) % 3; Shake(0.6f); break;
            case 3: S.bloom = (S.bloom + 3 + d) % 3; break;
            case 4: S.scale = (S.scale + 3 + d) % 3; MakeTargets(); break;
            case 5: S.scanlines ^= 1; break;
            case 6: S.rumble ^= 1; if (S.rumble) Rumble(DeviceForPlayer(0), 0.6f, 0.6f, 200); break;
            case 7: S.showFps ^= 1; break;
        }
    }
    if ((AnyConfirm() && A.sel == SET_N - 1) || AnyBack()) { PlaySfx(SFX_BACK, 0.6f, 1); SaveData(); GoState(ST_TITLE); A.sel = 4; }
}

static void SettingsDraw(void) {
    Dim(0.6f);
    TxtC(fTitle, "SETTINGS", VW / 2, 120, 100, WHITE);
    Panel((Rectangle){ VW / 2 - 520, 200, 1040, 740 }, C_P2);
    char mv[16], sv[16];
    snprintf(mv, sizeof(mv), "%d", S.musicVol); snprintf(sv, sizeof(sv), "%d", S.sfxVol);
    const char *vals[SET_N] = { mv, sv, OFFLOWFULL[S.shake], BLOOMQ[S.bloom], SCALES[S.scale], OFFON[S.scanlines], OFFON[S.rumble], OFFON[S.showFps], NULL };
    const char *labels[SET_N] = { "MUSIC VOLUME", "EFFECTS VOLUME", "SCREEN SHAKE", "BLOOM", "RENDER SCALE", "SCANLINES", "RUMBLE", "SHOW FPS", "BACK" };
    for (int i = 0; i < SET_N; i++) MenuItem(labels[i], vals[i], VW / 2, 270 + i * 76, 920, A.sel == i, C_P2);
    Footer("RENDER SCALE 75% OR BLOOM LOW IF YOU EVER SEE SLOWDOWN");
}

//------------------------------------------------------------------ scores
static int scoreHighlight = -1;

static void ScoresUpdate(void) {
    if (AnyConfirm() || AnyBack() || AnyPressed(BTN_START)) { PlaySfx(SFX_BACK, 0.6f, 1); scoreHighlight = -1; GoState(ST_TITLE); A.sel = 3; }
}

static void ScoresDraw(void) {
    Dim(0.6f);
    TxtC(fTitle, "HIGH SCORES", VW / 2, 120, 100, WHITE);
    Panel((Rectangle){ VW / 2 - 560, 210, 1120, 640 }, C_GOLD);
    TxtC(fUI, "CO-OP SURVIVAL", VW / 2, 260, 40, C_GOLD);
    for (int i = 0; i < NUM_HISCORES; i++) {
        float y = 330 + i * 56;
        bool hl = i == scoreHighlight && fmodf(A.t * 4, 1) < 0.7f;
        Color c = hl ? C_GOLD : (i == 0 ? WHITE : C_DIM);
        char buf[32];
        snprintf(buf, sizeof(buf), "%d.", i + 1); Txt(fUI, buf, VW / 2 - 420, y, 44, c, 0);
        Txt(fUI, HS[i].name, VW / 2 - 300, y, 44, c, 0);
        snprintf(buf, sizeof(buf), "%d", HS[i].score); Txt(fUI, buf, VW / 2 + 180, y, 44, c, 2);
        snprintf(buf, sizeof(buf), "WAVE %d", HS[i].wave); Txt(fUI, buf, VW / 2 + 420, y, 44, c, 2);
    }
    char buf[128];
    snprintf(buf, sizeof(buf), "VERSUS RECORD:   %d MATCHES     CYAN %d  -  %d MAGENTA", VSS.matches, VSS.winsP1, VSS.winsP2);
    TxtC(fUI, buf, VW / 2, 920, 38, C_DIM);
    Footer("PRESS A TO GO BACK");
}

//------------------------------------------------------------------ how to play
static void HowToUpdate(void) {
    if (AnyConfirm() || AnyBack() || AnyPressed(BTN_START)) { PlaySfx(SFX_BACK, 0.6f, 1); GoState(ST_TITLE); A.sel = 2; }
}

static void HowToDraw(void) {
    Dim(0.65f);
    TxtC(fTitle, "HOW TO PLAY", VW / 2, 110, 96, WHITE);
    Panel((Rectangle){ 120, 190, 820, 760 }, C_P1);
    Panel((Rectangle){ 980, 190, 820, 760 }, C_P2);
    const char *ctl[][2] = {
        { "LEFT STICK", "Move" }, { "RIGHT STICK", "Aim and fire" }, { "RT / RB", "Fire where you're facing" },
        { "A / LB / LT", "Dash (you're untouchable mid-dash)" }, { "START", "Pause" }, { "SELECT + START", "Hold to quit to Batocera" } };
    TxtC(fUI, "CONTROLS", 530, 240, 44, C_P1);
    for (int i = 0; i < 6; i++) {
        Txt(fUI, ctl[i][0], 170, 320 + i * 70, 36, WHITE, 0);
        Txt(fUI, ctl[i][1], 450, 320 + i * 70, 32, C_DIM, 0);
    }
    TxtC(fUI, "Versus: drain their bar. Shots bounce once.", 530, 780, 32, C_DIM);
    TxtC(fUI, "After 45 seconds the zone starts closing.", 530, 820, 32, C_DIM);
    TxtC(fUI, "Co-op: one hit kills. Ships are shared.", 530, 870, 32, C_DIM);
    TxtC(fUI, "POWER-UPS", 1390, 240, 44, C_P2);
    const char *desc[PU_COUNT] = { "Five-way shotgun burst", "Bullet hose, low damage", "Piercing beam, bounces twice",
                                   "Homing missile pairs", "Absorbs one hit", "Clears the screen (co-op only)" };
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < PU_COUNT; i++) {
        Vector2 hex[6]; for (int k = 0; k < 6; k++) hex[k] = VAng(k * PI / 3, 26);
        NeonPoly(hex, 6, V2(1060, 330 + i * 95), A.t + i, 1, PU_COL[i], 1);
    }
    EndBlendMode();
    for (int i = 0; i < PU_COUNT; i++) {
        TxtC(fUI, PU_LETTER[i], 1060, 332 + i * 95, 30, WHITE);
        Txt(fUI, PU_NAMES[i], 1110, 316 + i * 95, 36, PU_COL[i], 0);
        Txt(fUI, desc[i], 1110, 350 + i * 95, 28, C_DIM, 0);
    }
    Footer("PRESS A TO GO BACK");
}

//------------------------------------------------------------------ play: pause / results
static const char *PAUSE_ITEMS[] = { "RESUME", "RESTART", "MAIN MENU", "EXIT GAME" };

static void ToTitle(void) {
    StartVersus(true, -1, 3, true, 1);
    GoState(ST_TITLE); A.paused = false;
}

static void Restart(void) {
    if (W.mode == MODE_VS) LaunchVersus(); else LaunchCoop();
}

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
    bool ended = (W.mode == MODE_VS && W.phase == PH_MATCHEND && W.phaseT > 1.2f) || (W.mode == MODE_COOP && W.phase == PH_GAMEOVER && W.phaseT > 2.5f);
    if (ended) {
        if (W.mode == MODE_COOP && !W.newHi && HiScoreRank(W.score) >= 0) {
            W.newHi = true;
            memcpy(A.name, "AAA", 4); A.namePos = 0;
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

static void PlayDrawOverlay(void) {
    if (W.mode == MODE_VS && W.phase == PH_MATCHEND) {
        float a = Clamp(W.phaseT * 2, 0, 1);
        Dim(0.55f * a);
        Player *w = &W.pl[W.lastWinner];
        char buf[64];
        snprintf(buf, sizeof(buf), "%s WINS", PlayerName(W.lastWinner));
        float pop = 1 + fmaxf(0, 0.5f - W.phaseT) * 0.8f;
        TxtC(fTitle, buf, VW / 2 - 5, 200, 130 * pop, ColA(C_P2, 0.5f * a));
        TxtC(fTitle, buf, VW / 2 + 5, 200, 130 * pop, ColA(C_P1, 0.5f * a));
        TxtC(fTitle, buf, VW / 2, 200, 130 * pop, ColA(ColLerp(w->col, WHITE, 0.4f), a));
        if (W.phaseT > 0.6f) {
            Panel((Rectangle){ VW / 2 - 560, 320, 1120, 420 }, w->col);
            char s1[32], s2[32];
            snprintf(s1, 32, "%d", W.pl[0].roundWins); snprintf(s2, 32, "%d", W.pl[1].roundWins); StatRow("ROUNDS", s1, s2, 380);
            for (int k = 0; k < 2; k++) {
                Player *p = &W.pl[k];
                snprintf(k ? s2 : s1, 32, "%d%%", p->shots ? (int)(100.0f * p->hits / p->shots) : 0);
            }
            StatRow("ACCURACY", s1, s2, 450);
            snprintf(s1, 32, "%.0f", W.pl[0].dmgDealt * 10); snprintf(s2, 32, "%.0f", W.pl[1].dmgDealt * 10); StatRow("DAMAGE", s1, s2, 520);
            snprintf(s1, 32, "%d", W.pl[0].dashes); snprintf(s2, 32, "%d", W.pl[1].dashes); StatRow("DASHES", s1, s2, 590);
            snprintf(s1, 32, "%d", W.pl[0].pickups); snprintf(s2, 32, "%d", W.pl[1].pickups); StatRow("POWER-UPS", s1, s2, 660);
        }
        if (W.phaseT > 1.2f && !W.attract) {
            MenuItem("REMATCH", NULL, VW / 2, 820, 600, A.endSel == 0, w->col);
            MenuItem("MAIN MENU", NULL, VW / 2, 900, 600, A.endSel == 1, w->col);
        }
    }
    if (W.mode == MODE_COOP && W.phase == PH_GAMEOVER) {
        float a = Clamp(W.phaseT, 0, 1);
        Dim(0.55f * a);
        BigCenter("GAME OVER", 260, 130, C_RED, 1, a);
        char buf[64];
        snprintf(buf, sizeof(buf), "%ld", W.score);
        TxtC(fBig, buf, VW / 2, 430, 110, ColA(WHITE, a));
        snprintf(buf, sizeof(buf), "REACHED WAVE %d", W.wave);
        TxtC(fUI, buf, VW / 2, 520, 44, ColA(C_DIM, a));
        if (W.newHi) TxtC(fUI, "NEW HIGH SCORE", VW / 2, 590, 48, ColA(C_GOLD, a * (0.6f + 0.4f * sinf(A.t * 8))));
        if (W.phaseT > 2.5f) {
            MenuItem("TRY AGAIN", NULL, VW / 2, 720, 600, A.endSel == 0, C_GREEN);
            MenuItem("MAIN MENU", NULL, VW / 2, 800, 600, A.endSel == 1, C_GREEN);
        }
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
            scoreHighlight = HiScoreRank(W.score);
            InsertHiScore(A.name, W.score, W.wave);
            PlaySfx(SFX_LIFE, 0.6f, 1);
            StartVersus(true, -1, 3, true, 1);
            GoState(ST_SCORES);
        }
    }
}

static void NameDraw(void) {
    Dim(0.7f);
    BigCenter("NEW HIGH SCORE", 250, 110, C_GOLD, 1, 1);
    char buf[32]; snprintf(buf, sizeof(buf), "%ld", W.score);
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
