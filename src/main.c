// NEON CLASH - a neon arcade for two on Raspberry Pi 5 / Batocera
// Built with raylib (SDL2 + OpenGL ES 2.0 backend). Unity build: this file pulls in the rest.

#include "common.h"
#include "input.c"
#include "audio.c"
#include "fx.c"
#include "world.c"
#include "coop.c"
#include "ai.c"
#include "render.c"
#include "hockey.c"
#include "breakout.c"
#include "ui.c"

static void DrawUI(void) {
    switch (A.state) {
        case ST_TITLE: TitleDraw(); break;
        case ST_GAMES: GamesDraw(); break;
        case ST_VS_SETUP: VsSetupDraw(); break;
        case ST_COOP_SETUP: CoopSetupDraw(); break;
        case ST_HK_SETUP: HkSetupDraw(); break;
        case ST_BO_SETUP: BoSetupDraw(); break;
        case ST_SETTINGS: SettingsDraw(); break;
        case ST_SCORES: ScoresDraw(); break;
        case ST_HOWTO: HowToDraw(); break;
        case ST_JUKEBOX: JukeboxDraw(); break;
        case ST_NAME: NameDraw(); break;
        case ST_PLAY: PlayDrawOverlay(); break;
    }
}

static void UpdateUI(void) {
    switch (A.state) {
        case ST_TITLE: TitleUpdate(); break;
        case ST_GAMES: GamesUpdate(); break;
        case ST_VS_SETUP: VsSetupUpdate(); break;
        case ST_COOP_SETUP: CoopSetupUpdate(); break;
        case ST_HK_SETUP: HkSetupUpdate(); break;
        case ST_BO_SETUP: BoSetupUpdate(); break;
        case ST_SETTINGS: SettingsUpdate(); break;
        case ST_SCORES: ScoresUpdate(); break;
        case ST_HOWTO: HowToUpdate(); break;
        case ST_JUKEBOX: JukeboxUpdate(); break;
        case ST_NAME: NameUpdate(); break;
        case ST_PLAY: PlayUpdate(); break;
    }
}

static bool InGame(void) { return A.state == ST_PLAY || A.state == ST_NAME; }

static void RenderFrame(void) {
    BeginTextureMode(rtScene);
    ClearBackground(C_BG);
    BeginMode2D(WorldCamera());
    if (W.mode == MODE_HOCKEY) HockeyDraw();
    else if (W.mode == MODE_BREAKOUT) BreakoutDraw();
    else WorldDraw();
    EndMode2D();
    Camera2D hud = { 0 }; hud.zoom = A.renderScale;
    BeginMode2D(hud);
    if (InGame()) {
        switch (W.mode) {
            case MODE_VS: DrawHudVersus(); DrawPhaseOverlay(); break;
            case MODE_COOP: DrawHudCoop(); DrawPhaseOverlay(); break;
            case MODE_HOCKEY: HockeyHud(); HockeyOverlay(); break;
            case MODE_BREAKOUT: BreakoutHud(); BreakoutOverlay(); break;
        }
    }
    DrawUI();
    if (A.msgT > 0) {
        float a = Clamp(A.msgT, 0, 1);
        DrawRectangle(VW / 2 - 520, VH - 200, 1040, 60, ColA((Color){ 10, 10, 30, 255 }, 0.9f * a));
        TxtC(fUI, A.msg, VW / 2, VH - 170, 36, ColA(C_GOLD, a));
    }
    if (A.quitHold > 0.05f) {
        DrawRectangle(VW / 2 - 300, VH - 120, 600, 14, (Color){ 30, 30, 50, 230 });
        DrawRectangle(VW / 2 - 300, VH - 120, (int)(600 * Clamp(A.quitHold, 0, 1)), 14, C_RED);
        TxtC(fUI, "KEEP HOLDING TO EXIT", VW / 2, VH - 150, 34, C_RED);
    }
    EndMode2D();
    EndTextureMode();

    PostProcess();

    BeginDrawing();
    ClearBackground(BLACK);
    Composite(GetScreenWidth(), GetScreenHeight());
    if (S.showFps) {
        DrawRectangle(6, 6, 560, 34, (Color){ 0, 0, 0, 160 });
        DrawText(TextFormat("%d FPS  CPU %.1fms  FRAME %.1fms  RES %d%%", GetFPS(), A.cpuMs, A.frameMs, (int)(A.renderScale * 100 + 0.5f)), 12, 12, 22, GREEN);
    }
    A.cpuMs = A.cpuMs * 0.9f + (float)((GetTime() - A.frameStart) * 1000.0) * 0.1f;
    EndDrawing();
}

static void MusicMood(void) {
    float m = 0.0f;
    if (A.state == ST_JUKEBOX) return;   // the jukebox sets intensity itself
    if (A.state == ST_PLAY && !A.paused) {
        m = 1.0f;
        switch (W.mode) {
            case MODE_VS:
                if (W.stormInset > 0 || (W.pl[0].hp < 4 || W.pl[1].hp < 4) || W.round >= 3) m = 2.0f;
                if (W.phase == PH_MATCHEND) m = 0.6f;
                break;
            case MODE_COOP:
                if (W.wave >= 4 || CountEnemies() > 40) m = 2.0f;
                if (W.phase == PH_GAMEOVER) m = 0.0f;
                break;
            case MODE_HOCKEY:
                if (HK.score[0] >= HK.firstTo - 2 || HK.score[1] >= HK.firstTo - 2) m = 2.0f;
                if (W.phase == PH_MATCHEND) m = 0.6f;
                break;
            case MODE_BREAKOUT:
                if (BO.level >= 3 || CountBalls() > 2 || BO.combo >= 10) m = 2.0f;
                if (W.phase == PH_GAMEOVER) m = 0.0f;
                break;
        }
    }
    A.musicIntensity = m;
}

static int shuffleTrack = 3; static float shuffleT = 0; static int shuffleMode = -1;
static int DesiredTrack(float dt) {
    if (A.state == ST_JUKEBOX) return A.jukeSel;
    if (S.music >= 1 && S.music <= NUM_TRACKS) return S.music - 1;
    if (S.music == NUM_TRACKS + 1) {
        shuffleT += dt;
        int key = InGame() ? W.mode * 1000 + W.wave + BO.level : -1;
        if (shuffleT > 150 || key != shuffleMode) { int n; do n = rand() % NUM_TRACKS; while (n == shuffleTrack); shuffleTrack = n; shuffleT = 0; shuffleMode = key; }
        return shuffleTrack;
    }
    if (!InGame()) return 1;
    switch (W.mode) {
        case MODE_VS: { int t[NUM_ARENAS] = { 0, 4, 5, 3, 0, 2, 7 }; return t[W.arena]; }
        case MODE_COOP: return BossWave(W.wave) ? 3 : (W.wave % 5 == 0) ? 6 : W.track;
        case MODE_HOCKEY: return 2;
        case MODE_BREAKOUT: return W.track;
    }
    return 0;
}

// AUTO render scale: if the GPU can't hold 60 during play, drop the resolution a notch
static void AutoScale(float dt) {
    if (S.scale != 0 || A.testMode || A.state != ST_PLAY || A.paused) { A.autoFrames = 0; A.autoAccum = 0; A.autoCpu = 0; return; }
    A.autoFrames++; A.autoAccum += dt; A.autoCpu += A.cpuMs;
    if (A.autoFrames >= 180) {
        float avg = (float)(A.autoAccum / A.autoFrames) * 1000.0f, cpu = (float)(A.autoCpu / A.autoFrames);
        if (avg > 18.5f && cpu < avg * 0.6f && A.autoScale > 0.7f) {
            A.autoScale = A.autoScale > 0.9f ? 0.85f : 0.75f;
            MakeTargets();
            TraceLog(LOG_INFO, "NEONCLASH: auto scale -> %.0f%% (frame %.1fms, cpu %.1fms)", A.autoScale * 100, avg, cpu);
        }
        A.autoFrames = 0; A.autoAccum = 0; A.autoCpu = 0;
    }
}

static int testMap = -1;
int main(int argc, char **argv) {
    const char *testScenario = NULL; const char *shotPrefix = "shot";
    int startWave = 1, firstTo = 3;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--windowed")) A.windowed = true;
        else if (!strcmp(argv[i], "--test") && i + 2 < argc) { A.testMode = true; A.testFrames = atoi(argv[++i]); testScenario = argv[++i]; A.windowed = true; }
        else if (!strcmp(argv[i], "--prefix") && i + 1 < argc) shotPrefix = argv[++i];
        else if (!strcmp(argv[i], "--wave") && i + 1 < argc) startWave = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--map") && i + 1 < argc) testMap = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--first") && i + 1 < argc) firstTo = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--shots") && i + 1 < argc) A.testShotEvery = atoi(argv[++i]);
    }
#ifdef _WIN32
    if (!A.testMode) { freopen("log.txt", "w", stdout); freopen("log.txt", "a", stderr); setvbuf(stdout, NULL, _IONBF, 0); }   // no console on Windows
#endif
    srand((unsigned)time(NULL));
    for (int i = 1; i < argc; i++) if (!strcmp(argv[i], "--music-preview")) { RenderMusicPreview("music_preview.wav", 16); return 0; }
    LoadData();
    A.autoScale = 1.0f;
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (FileExists("gamecontrollerdb.txt")) {
        SDL_Init(SDL_INIT_GAMECONTROLLER);
        SDL_GameControllerAddMappingsFromFile("gamecontrollerdb.txt");
    }

    int w = 1280, h = 720;
    unsigned int flags = FLAG_VSYNC_HINT;
    if (A.testMode) { w = 1920; h = 1080; flags = 0; }
    else if (!A.windowed) {
        if (SDL_Init(SDL_INIT_VIDEO) == 0) {
            SDL_DisplayMode dm;
            if (SDL_GetDesktopDisplayMode(0, &dm) == 0 && dm.w > 0) { w = dm.w; h = dm.h; }
        }
        flags |= FLAG_FULLSCREEN_MODE;
    } else flags |= FLAG_WINDOW_RESIZABLE;
    SetConfigFlags(flags);
    InitWindow(w, h, GAME_TITLE);
    SetExitKey(KEY_NULL);
    if (!A.windowed) HideCursor();
    TraceLog(LOG_INFO, "NEONCLASH: v%s window %dx%d render %dx%d", GAME_VERSION, w, h, GetRenderWidth(), GetRenderHeight());

    bool rec = testScenario && !strcmp(testScenario, "record");
    if (rec) AudioInitRecord(A.testFrames + 2); else AudioInit();
    FxInitResources();
    InputScan();
    StartAttract(0);
    A.state = ST_TITLE;

    if (A.testMode) {
        if (!strcmp(testScenario, "coop")) {
            S.coopP2 = 1; StartCoop(true, true); W.pl[0].cpu = true; W.pl[0].ai.diff = 2;
            if (startWave > 1 || testMap >= 0) { W.wave = startWave - 1; BuildCoopMap(testMap >= 0 ? testMap : PickCoopMap(startWave), 1); StartWave(startWave); }
            A.state = ST_PLAY;
        } else if (!strcmp(testScenario, "revive")) {
            StartCoop(true, true); W.pl[0].cpu = true; W.pl[0].ai.diff = 2; A.state = ST_PLAY;
        } else if (!strcmp(testScenario, "coopsolo")) {
            StartCoop(false, false); W.pl[0].cpu = true; W.pl[0].ai.diff = 1;
            if (startWave > 1) StartWave(startWave);
            A.state = ST_PLAY;
        } else if (!strcmp(testScenario, "vs")) { StartVersus(false, startWave - 1, firstTo, true, 2); W.pl[0].cpu = true; W.pl[0].ai.diff = 2; A.state = ST_PLAY; }
        else if (!strcmp(testScenario, "hockey")) { StartHockey(true, 2, firstTo, startWave, startWave > 1, true); W.attract = false; A.state = ST_PLAY; }
        else if (!strcmp(testScenario, "breakout")) { StartBreakout(true, 1); W.attract = false; if (startWave > 1) StartBreakoutLevel(startWave); A.state = ST_PLAY; }
        else if (!strcmp(testScenario, "breakoutsolo")) { StartBreakout(false, 2); W.pl[0].cpu = true; if (startWave > 1) StartBreakoutLevel(startWave); A.state = ST_PLAY; }
        else if (!strcmp(testScenario, "games")) A.state = ST_GAMES;
        else if (!strcmp(testScenario, "setup")) A.state = ST_VS_SETUP;
        else if (!strcmp(testScenario, "hksetup")) A.state = ST_HK_SETUP;
        else if (!strcmp(testScenario, "settings")) A.state = ST_SETTINGS;
        else if (!strcmp(testScenario, "howto")) { A.state = ST_HOWTO; A.page = startWave - 1; }
        else if (!strcmp(testScenario, "scores")) { A.state = ST_SCORES; A.page = startWave - 1; }
        else if (!strcmp(testScenario, "name2")) { StartCoop(true, false); W.pl[0].score = 54210; W.pl[1].score = 41790; W.score = 96000; W.wave = 7; A.state = ST_NAME; A.nameTwo = true; memcpy(A.name, "CLV", 4); memcpy(A.name2, "AAA", 4); A.nameDone[0] = true; A.namePos2 = 1; A.nameTable = 0; }
        else if (!strcmp(testScenario, "jukebox")) A.state = ST_JUKEBOX;
    }

    if (A.testMode && !strcmp(testScenario, "hksim")) {
        // hockey soak test: CPU v CPU with power-ups and multi-puck, count frames of live play with no puck
        for (int pk = 1; pk <= 3; pk++) {
            long empty = 0, fight = 0; int matches = 0, goals = 0;
            srand(99 + pk);
            StartHockey(true, 1, 7, pk, pk == 2, true); A.state = ST_PLAY;
            for (int f = 0; f < A.testFrames; f++) {
                WorldStep(FDT);
                if (W.phase == PH_FIGHT) {
                    fight++;
                    int live = 0; for (int i = 0; i < HK_MAX_PUCKS; i++) if (HK.pk[i].active) live++;
                    if (live == 0) empty++;
                }
                if (W.phase == PH_MATCHEND || (W.phase == PH_ROUNDEND && W.phaseT > 3)) {
                    if (HK.score[0] >= HK.firstTo || HK.score[1] >= HK.firstTo) { matches++; goals += HK.score[0] + HK.score[1]; StartHockey(true, 1, 7, pk, pk == 2, true); A.state = ST_PLAY; }
                }
            }
            printf("pucks %d: %.1f min of play, %d matches, %d goals, longest-gap check: %ld empty frames (%.2f%%)\n",
                   pk, fight / 3600.0f, matches, goals, empty, 100.0 * empty / (fight ? fight : 1));
            fflush(stdout);
        }
        CloseWindow();
        return 0;
    }
    if (A.testMode && !strcmp(testScenario, "sim")) {
        // balance check: two CPUs play co-op with no rendering, several runs per difficulty
        int runs = firstTo > 0 ? firstTo : 4;
        for (int d = 0; d < 4; d++) {
            int tot = 0, best = 0, worst = 999; long sc = 0; int bossKills = 0;
            for (int r = 0; r < runs; r++) {
                S.coopDiff = d; srand(1234 + r * 77 + d);
                StartCoop(true, true); W.pl[0].cpu = true; W.pl[0].ai.diff = (d == 0 ? 2 : 1);
                A.state = ST_PLAY;
                int f = 0, lastWave = 0; bool bossSeen = false;
                while (f < A.testFrames && W.phase != PH_GAMEOVER) {
                    WorldStep(FDT); f++;
                    for (int i = 0; i < MAX_ENEMIES; i++) if (W.en[i].active && IsBoss(W.en[i].type)) bossSeen = true;
                    if (W.wave != lastWave) { if (bossSeen && BossWave(lastWave)) bossKills++; bossSeen = false; lastWave = W.wave; }
                }
                tot += W.wave; sc += W.score; if (W.wave > best) best = W.wave; if (W.wave < worst) worst = W.wave;
                printf("  %s run %d: wave %d score %ld  (%s, %.1f min)\n", DIFF_NAMES[d], r, W.wave, W.score, W.phase == PH_GAMEOVER ? "dead" : "still alive", f / 3600.0f);
            }
            printf("%s: avg wave %.1f  best %d  worst %d  avg score %ld  bosses beaten %d\n", DIFF_NAMES[d], (float)tot / runs, best, worst, sc / runs, bossKills);
            fflush(stdout);
        }
        CloseWindow();
        return 0;
    }

    FILE *vid = NULL;
    if (rec) {
        vid = popen("ffmpeg -y -loglevel error -f rawvideo -pix_fmt rgba -s 1920x1080 -r 60 -i - -c:v libx264 -preset veryfast -crf 21 -pix_fmt yuv420p rec_video.mp4", "w");
        A.testShotEvery = 1000000;
    }
    double acc = 0;
    int frame = 0, shotN = 0;
    double simTime = 0, renderTime = 0;
    while (!A.quit && (!WindowShouldClose() || A.testMode)) {
        if (IsKeyPressed(KEY_F11) && !A.testMode) {   // PC: switch between fullscreen and a window
            if (IsWindowFullscreen()) { ToggleFullscreen(); SetWindowSize(1280, 720); SetWindowPosition(100, 100); ShowCursor(); }
            else { int m = GetCurrentMonitor(); SetWindowSize(GetMonitorWidth(m), GetMonitorHeight(m)); ToggleFullscreen(); HideCursor(); }
        }
        A.frameStart = GetTime();
        float frameDt = A.testMode ? FDT : GetFrameTime();
        if (frameDt > 0.1f) frameDt = 0.1f;
        A.frameMs = A.frameMs * 0.9f + frameDt * 1000 * 0.1f;
        A.t += frameDt;
        if (A.msgT > 0) A.msgT -= frameDt;
        InputUpdate(frameDt);
        if ((IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT)) && IsKeyPressed(KEY_F4)) A.quit = true;
        if (QuitComboHeld()) { A.quitHold += frameDt; if (A.quitHold >= 1.0f) A.quit = true; } else A.quitHold = 0;

        if (A.testMode && !strcmp(testScenario, "revive") && frame == 200) { W.pl[1].pos = V2(AL + 200, AT + 150); DownPlayer(&W.pl[1]); W.pl[0].pos = V2(AR - 200, AB - 150); }
        if (rec) {
            // scripted montage: title, game picker, air hockey, breakout co-op, shooter co-op with map change
            if (frame == 60 || frame == 90) { A.sel = (A.sel + 1) % TITLE_N; PlaySfx(SFX_MOVE, 0.5f, 1); }
            if (frame == 120) { A.sel = 0; PlaySfx(SFX_MOVE, 0.5f, 1); }
            if (frame == 150) { PlaySfx(SFX_SELECT, 0.6f, 1); GoState(ST_GAMES); A.gameSel = 0; }
            if (frame == 190 || frame == 230 || frame == 270) { A.gameSel++; PlaySfx(SFX_MOVE, 0.5f, 1); }
            if (frame == 310) { A.gameSel = 2; PlaySfx(SFX_MOVE, 0.5f, 1); }
            if (frame == 350) { PlaySfx(SFX_SELECT, 0.6f, 1); StartHockey(true, 3, 7, 2, true, true); W.attract = false; W.pl[0].ai.diff = 2; W.pl[1].ai.diff = 2; A.state = ST_PLAY; }
            if (frame == 1500) { StartBreakout(true, 1); W.attract = false; StartBreakoutLevel(6); A.state = ST_PLAY; }
            if (frame == 2700) {
                S.coopDiff = 2;
                StartCoop(true, true); W.pl[0].cpu = true; W.pl[0].ai.diff = 2;
                W.wave = 8; BuildCoopMap(CM_ORBIT, 1); StartWave(9); W.score = 86400; W.mult = 5;
                A.state = ST_PLAY;
            }
            if (frame == 3900) {
                long keep = W.score;
                StartCoop(true, true); W.pl[0].cpu = true; W.pl[0].ai.diff = 2;
                W.wave = 9; BuildCoopMap(CM_OPEN, 1); StartWave(10); W.score = keep; W.mult = 3;
                A.state = ST_PLAY;
            }
        } else {
            UpdateUI();
            // title background cycles through the three games
            if (!InGame()) {
                A.attractT += frameDt;
                if (A.attractT > 40) StartAttract(A.attractMode + 1);
            }
        }
        double t0 = GetTime();
        if (!(A.state == ST_PLAY && A.paused)) {
            acc += frameDt;
            int steps = 0;
            while (acc >= FDT && steps < 4) { WorldStep(FDT); acc -= FDT; steps++; }
            if (steps == 4) acc = 0;
        }
        double t1 = GetTime();
        MusicMood();
        int track = DesiredTrack(frameDt);
        if (rec) AudioRecordFrame(frame, A.musicIntensity, track);
        else AudioUpdate(track, S.music == NUM_TRACKS + 2 && A.state != ST_JUKEBOX);
        RenderFrame();
        AutoScale(frameDt);
        double t2 = GetTime();
        simTime += t1 - t0; renderTime += t2 - t1;
        frame++;
        if (vid) {
            Image img = LoadImageFromScreen();
            if (img.width != 1920 || img.height != 1080) ImageResize(&img, 1920, 1080);
            fwrite(img.data, 1, 1920 * 1080 * 4, vid);
            UnloadImage(img);
        }
        if (A.testMode) {
            int every = A.testShotEvery > 0 ? A.testShotEvery : A.testFrames / 4;
            if (frame % every == 0) TakeScreenshot(TextFormat("%s_%02d.png", shotPrefix, shotN++));
            if (frame >= A.testFrames) break;
        }
    }
    if (A.testMode) TraceLog(LOG_INFO, "NEONCLASH: %d frames, sim %.2f ms/frame, render(cpu side) %.2f ms/frame, mode %d phase %d, enemies %d, wave %d, score %ld, bo level %d score %ld lives %d, hk %d-%d",
                             frame, simTime * 1000 / frame, renderTime * 1000 / frame, W.mode, W.phase, CountEnemies(), W.wave, W.score, BO.level, BO.score, BO.lives, HK.score[0], HK.score[1]);
    if (vid) { pclose(vid); AudioWriteWav("rec_audio.wav", frame); }
    if (!A.testMode) SaveData();
    CloseWindow();
    return 0;
}
