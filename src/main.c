// NEON CLASH - a two player neon arena shooter for Raspberry Pi 5 / Batocera
// Built with raylib (SDL2 + OpenGL ES 2.0 backend). Unity build: this file pulls in the rest.

#include "common.h"
#include "input.c"
#include "audio.c"
#include "fx.c"
#include "world.c"
#include "ai.c"
#include "render.c"
#include "ui.c"

static void DrawUI(void) {
    switch (A.state) {
        case ST_TITLE: TitleDraw(); break;
        case ST_VS_SETUP: VsSetupDraw(); break;
        case ST_COOP_SETUP: CoopSetupDraw(); break;
        case ST_SETTINGS: SettingsDraw(); break;
        case ST_SCORES: ScoresDraw(); break;
        case ST_HOWTO: HowToDraw(); break;
        case ST_NAME: NameDraw(); break;
        case ST_PLAY: PlayDrawOverlay(); break;
    }
}

static void UpdateUI(void) {
    switch (A.state) {
        case ST_TITLE: TitleUpdate(); break;
        case ST_VS_SETUP: VsSetupUpdate(); break;
        case ST_COOP_SETUP: CoopSetupUpdate(); break;
        case ST_SETTINGS: SettingsUpdate(); break;
        case ST_SCORES: ScoresUpdate(); break;
        case ST_HOWTO: HowToUpdate(); break;
        case ST_NAME: NameUpdate(); break;
        case ST_PLAY: PlayUpdate(); break;
    }
}

static void RenderFrame(void) {
    BeginTextureMode(rtScene);
    ClearBackground(C_BG);
    BeginMode2D(WorldCamera());
    WorldDraw();
    EndMode2D();
    Camera2D hud = { 0 }; hud.zoom = A.renderScale;
    BeginMode2D(hud);
    bool showHud = A.state == ST_PLAY || A.state == ST_NAME;
    if (showHud) {
        if (W.mode == MODE_VS) DrawHudVersus(); else DrawHudCoop();
        DrawPhaseOverlay();
    }
    DrawUI();
    // quit hold indicator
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
    if (S.showFps) DrawText(TextFormat("%d FPS", GetFPS()), 12, 12, 24, GREEN);
    EndDrawing();
}

static void MusicMood(void) {
    float m = 0.0f;
    if (A.state == ST_PLAY && !A.paused) {
        m = 1.0f;
        if (W.mode == MODE_VS) {
            if (W.stormInset > 0 || (W.pl[0].hp < 4 || W.pl[1].hp < 4) || W.round >= 3) m = 2.0f;
            if (W.phase == PH_MATCHEND) m = 0.6f;
        } else {
            if (W.wave >= 4 || CountEnemies() > 40) m = 2.0f;
            if (W.phase == PH_GAMEOVER) m = 0.0f;
        }
    }
    A.musicIntensity = m;
}

int main(int argc, char **argv) {
    const char *testScenario = NULL; const char *shotPrefix = "shot";
    int startWave = 1, firstTo = 3;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--windowed")) A.windowed = true;
        else if (!strcmp(argv[i], "--test") && i + 2 < argc) { A.testMode = true; A.testFrames = atoi(argv[++i]); testScenario = argv[++i]; A.windowed = true; }
        else if (!strcmp(argv[i], "--prefix") && i + 1 < argc) shotPrefix = argv[++i];
        else if (!strcmp(argv[i], "--wave") && i + 1 < argc) startWave = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--first") && i + 1 < argc) firstTo = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--shots") && i + 1 < argc) A.testShotEvery = atoi(argv[++i]);
    }
    srand((unsigned)time(NULL));
    LoadData();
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
    TraceLog(LOG_INFO, "NEONCLASH: window %dx%d render %dx%d", w, h, GetRenderWidth(), GetRenderHeight());

    if (testScenario && !strcmp(testScenario, "record")) AudioInitRecord(A.testFrames + 2); else AudioInit();
    FxInitResources();
    InputScan();
    StartVersus(true, -1, 3, true, 1);
    A.state = ST_TITLE;

    if (A.testMode) {
        if (!strcmp(testScenario, "coop")) {
            S.coopP2 = 1; StartCoop(true, true); W.pl[0].cpu = true; W.pl[0].ai.diff = 2;
            if (startWave > 1) StartWave(startWave);
            A.state = ST_PLAY;
        } else if (!strcmp(testScenario, "vs")) { StartVersus(false, startWave - 1, firstTo, true, 2); W.pl[0].cpu = true; W.pl[0].ai.diff = 2; A.state = ST_PLAY; }
        else if (!strcmp(testScenario, "setup")) A.state = ST_VS_SETUP;
        else if (!strcmp(testScenario, "settings")) A.state = ST_SETTINGS;
        else if (!strcmp(testScenario, "howto")) A.state = ST_HOWTO;
        else if (!strcmp(testScenario, "scores")) A.state = ST_SCORES;
    }

    bool rec = A.testMode && !strcmp(testScenario, "record");
    FILE *vid = NULL;
    if (rec) {
        vid = popen("ffmpeg -y -loglevel error -f rawvideo -pix_fmt rgba -s 1920x1080 -r 60 -i - -c:v libx264 -preset veryfast -crf 21 -pix_fmt yuv420p rec_video.mp4", "w");
        A.testShotEvery = 1000000;
    }
    double acc = 0;
    int frame = 0, shotN = 0;
    double simTime = 0, renderTime = 0;
    while (!A.quit && (!WindowShouldClose() || A.testMode)) {
        float frameDt = A.testMode ? FDT : GetFrameTime();
        if (frameDt > 0.1f) frameDt = 0.1f;
        A.t += frameDt;
        InputUpdate(frameDt);
        if ((IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT)) && IsKeyPressed(KEY_F4)) A.quit = true;
        if (QuitComboHeld()) { A.quitHold += frameDt; if (A.quitHold >= 1.0f) A.quit = true; } else A.quitHold = 0;

        if (rec) {
            // scripted montage: title menu, versus on Singularity, then co-op at wave 7
            if (frame == 70 || frame == 110 || frame == 150) { A.sel = (A.sel + 1) % TITLE_N; PlaySfx(SFX_MOVE, 0.5f, 1); }
            if (frame == 190) { A.sel = 0; PlaySfx(SFX_MOVE, 0.5f, 1); }
            if (frame == 230) {
                PlaySfx(SFX_SELECT, 0.6f, 1);
                StartVersus(false, 3, 2, true, 1); W.pl[0].cpu = true; W.pl[0].ai.diff = 2;
                A.state = ST_PLAY;
            }
            if (frame == 2350) {
                S.coopP2 = 1; StartCoop(true, true); W.pl[0].cpu = true; W.pl[0].ai.diff = 2;
                StartWave(7); W.score = 48250; W.mult = 4;
                A.state = ST_PLAY;
            }
        } else
        UpdateUI();
        double t0 = GetTime();
        if (!(A.state == ST_PLAY && A.paused)) {
            acc += frameDt;
            int steps = 0;
            while (acc >= FDT && steps < 4) { WorldStep(FDT); acc -= FDT; steps++; }
            if (steps == 4) acc = 0;
        }
        double t1 = GetTime();
        MusicMood();
        if (rec) AudioRecordFrame(frame, A.musicIntensity); else AudioUpdate();
        RenderFrame();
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
    if (A.testMode) TraceLog(LOG_INFO, "NEONCLASH: %d frames, sim %.2f ms/frame, render(cpu side) %.2f ms/frame, enemies %d, wave %d, score %ld",
                             frame, simTime * 1000 / frame, renderTime * 1000 / frame, CountEnemies(), W.wave, W.score);
    if (vid) { pclose(vid); AudioWriteWav("rec_audio.wav", frame); }
    SaveData();
    CloseWindow();
    return 0;
}
