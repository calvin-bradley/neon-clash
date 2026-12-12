// NEON CLASH - shared types, constants and globals (unity build)
#ifndef NC_COMMON_H
#define NC_COMMON_H

#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdbool.h>
#include <time.h>

#define GAME_TITLE   "NEON CLASH"
#define GAME_VERSION "1.3"

// Virtual resolution. Everything is laid out in this space.
#define VW 1920
#define VH 1080
#define FDT (1.0f/60.0f)

// Arena bounds
#define AL 40.0f
#define AT 116.0f
#define AR 1880.0f
#define AB 1048.0f
#define ACX ((AL+AR)*0.5f)
#define ACY ((AT+AB)*0.5f)

#define MAX_PARTICLES 7000
#define MAX_BULLETS   700
#define MAX_ENEMIES   320
#define MAX_POWERUPS  12
#define MAX_WALLS     32
#define MAX_TEXTS     40
#define MAX_RINGS     48
#define MAX_BEAMS     24
#define MAX_WAVES_FX  4
#define TRAIL_LEN     18

#define PLAYER_R 17.0f

//------------------------------------------------------------------ helpers
static inline float frand(void) { return (float)rand() / (float)RAND_MAX; }
static inline float frange(float a, float b) { return a + (b - a) * frand(); }
static inline Vector2 V2(float x, float y) { return (Vector2){ x, y }; }
static inline Vector2 VAng(float a, float l) { return (Vector2){ cosf(a) * l, sinf(a) * l }; }
static inline Vector2 VPerp(Vector2 v) { return (Vector2){ -v.y, v.x }; }
static inline Color ColA(Color c, float a) { if (a < 0) a = 0; if (a > 1) a = 1; c.a = (unsigned char)(c.a * a); return c; }
static inline Color ColLerp(Color a, Color b, float t) {
    if (t < 0) t = 0; if (t > 1) t = 1;
    return (Color){ (unsigned char)(a.r + (b.r - a.r) * t), (unsigned char)(a.g + (b.g - a.g) * t),
                    (unsigned char)(a.b + (b.b - a.b) * t), (unsigned char)(a.a + (b.a - a.a) * t) };
}
static inline float AngDiff(float a, float b) { float d = b - a; while (d > PI) d -= 2 * PI; while (d < -PI) d += 2 * PI; return d; }
static inline float Approach(float v, float target, float step) { if (v < target) { v += step; if (v > target) v = target; } else { v -= step; if (v < target) v = target; } return v; }

//------------------------------------------------------------------ palette
static const Color C_P1    = { 0, 236, 255, 255 };
static const Color C_P2    = { 255, 46, 206, 255 };
static const Color C_BG    = { 4, 4, 14, 255 };
static const Color C_GRID  = { 38, 52, 150, 255 };
static const Color C_WHITE = { 255, 255, 255, 255 };
static const Color C_GOLD  = { 255, 214, 64, 255 };
static const Color C_RED   = { 255, 52, 64, 255 };
static const Color C_GREEN = { 70, 255, 140, 255 };
static const Color C_DIM   = { 140, 150, 200, 255 };

//------------------------------------------------------------------ settings / save
typedef struct {
    int musicVol, sfxVol;   // 0..10
    int shake;              // 0 off, 1 low, 2 full
    int bloom;              // 0 off, 1 low, 2 high
    int scale;              // 0 auto, 1 100%, 2 85%, 3 75%, 4 50%
    int scanlines;          // 0/1
    int showFps;            // 0/1
    int rumble;             // 0/1
    int firstTo;            // 3,5,7 index 0..2
    int p2Mode;             // vs: 0 human 1 cpu easy 2 cpu normal 3 cpu hard
    int arenaSel;           // index, last = random
    int coopP2;             // 0 human 1 cpu 2 none
    int music;              // 0 auto, 1..NUM_TRACKS fixed track, NUM_TRACKS+1 shuffle, NUM_TRACKS+2 my music
    int hkP2, hkFirstTo, hkPucks, hkWell, hkPowerups;
    int boP2;               // 0 human 1 cpu 2 solo
    int coopDiff;           // 0 casual 1 normal 2 hard 3 insane
} Settings;

typedef struct { char name[4]; char name2[4]; int score; int wave; int players; int diff; } HiScore;
#define NUM_HISCORES 8

typedef struct { int matches, winsP1, winsP2, bestStreak; } VsStats;

static Settings S = { 7, 8, 2, 2, 0, 1, 0, 1, 0, 2, 0, 1, 0, 2, 0, 0, 0, 1, 0, 1 };
// high score tables: 0 shooter co-op, 1 shooter solo, 2 breakout co-op, 3 breakout solo
#define NUM_TABLES 4
static HiScore HST[NUM_TABLES][NUM_HISCORES];
static VsStats VSS;                 // shooter versus
static VsStats HKS;                 // air hockey

//------------------------------------------------------------------ input
enum { BTN_A, BTN_B, BTN_X, BTN_Y, BTN_LB, BTN_RB, BTN_START, BTN_BACK, BTN_GUIDE,
       BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_LT, BTN_RT, BTN_COUNT };

typedef struct {
    Vector2 move, aim;
    float aimMag;
    bool btn[BTN_COUNT];
} PadRaw;

#define DEV_KB   4
#define NUM_DEV  5
typedef struct {
    bool active;
    SDL_GameController *gc;
    SDL_Joystick *js;
    SDL_JoystickID id;
    char name[48];
    PadRaw cur, prev;
    float holdT[4];     // nav repeat timers (up, down, left, right)
    bool navEv[4];      // nav event this frame
} Pad;

static Pad pads[NUM_DEV];

//------------------------------------------------------------------ fx types
enum { PK_DOT, PK_SPARK, PK_SHARD, PK_SMOKE };
typedef struct {
    Vector2 pos, vel;
    float life, maxLife, size, drag, rot, rotV;
    Color col;
    unsigned char kind, active;
} Particle;

typedef struct { bool active; Vector2 pos; float r, maxR, life, maxLife, width; Color col; } Ring;
typedef struct { bool active; Vector2 pts[6]; int n; float life, maxLife, width; Color col; } Beam;
typedef struct { bool active; Vector2 pos, vel; float life, maxLife, size; Color col; char txt[32]; } FText;
typedef struct { bool active; Vector2 pos; float t, dur, strength; } ShockFx;

//------------------------------------------------------------------ gameplay types
enum { W_BLASTER, W_SPREAD, W_RAPID, W_RAIL, W_HOMING, W_COUNT };
static const char *WEAPON_NAMES[W_COUNT] = { "BLASTER", "SPREAD", "RAPID", "RAILGUN", "SWARM" };

enum { PU_SPREAD, PU_RAPID, PU_RAIL, PU_HOMING, PU_SHIELD, PU_NOVA, PU_REPAIR, PU_COUNT };
static const char *PU_LETTER[PU_COUNT] = { "S", "R", "L", "M", "O", "N", "+" };
static const char *PU_NAMES[PU_COUNT]  = { "SPREAD", "RAPID FIRE", "RAILGUN", "SWARM MISSILES", "SHIELD", "NOVA BOMB", "REPAIR" };
static const Color PU_COL[PU_COUNT] = {
    { 255, 170, 40, 255 }, { 255, 240, 60, 255 }, { 120, 255, 255, 255 },
    { 255, 90, 90, 255 }, { 90, 160, 255, 255 }, { 255, 255, 255, 255 }, { 70, 255, 140, 255 } };

typedef struct {
    float strafeDir, strafeT, thinkT, reactT, wobbleT, dashLock;
    float aimAng;
    Vector2 moveDir;
    int diff;           // 0 easy 1 normal 2 hard
    bool fireHold;
} AIState;

typedef struct {
    bool active, alive, cpu;
    int dev, idx;
    Color col;
    Vector2 pos, vel, aimDir, dashDir;
    float angle;
    float hp, maxHp, dispHp;
    float invuln, dashT, dashCD, fireCD, hitFlash, spawnT, respawnT, stormTick, thrust;
    int weapon; float weaponT;
    float shieldT;
    Vector2 trail[TRAIL_LEN]; int trailHead; float trailTimer;
    PadRaw in, inPrev;
    AIState ai;
    int roundWins;
    long score;             // this player's own points in the co-op games
    // co-op: health, downed and revive
    bool downed, out;
    float downT, reviveT, healT;
    // stats
    int shots, hits, dashes, pickups, kills, deaths;
    float dmgDealt;
} Player;

enum { BK_NORMAL, BK_MISSILE, BK_ENEMY };
typedef struct {
    bool active;
    Vector2 pos, vel;
    float life, radius, dmg, age;
    int owner, kind, bounces;
    Color col;
} Bullet;

enum { E_DRIFTER, E_SEEKER, E_DODGER, E_SPLITTER, E_MINI, E_GUNNER, E_WELL, E_CHARGER, E_SNIPER, E_BOSS,
       E_WARDEN, E_HYDRA, E_POD, E_BRUTE, E_TWIN, E_HIVE, E_COUNT };
typedef struct {
    bool active;
    int type;
    Vector2 pos, vel;
    float hp, maxHp, radius, t, spawnT, angle, hitFlash, fireCD, dodgeCD;
    int score;
    int state; float stateT, shield; bool elite; Vector2 aimDir;
    int link; float aux;    // link: partner/parent enemy index (twins, hydra pods)
} Enemy;

typedef struct { bool active; Vector2 pos; int type; float life, t; } PowerUp;
typedef struct {
    Rectangle r, base;      // current and resting rectangle
    float rise;             // 0 sunk into the grid .. 1 fully up (solid above 0.5)
    float moveAmp, moveAmp2, moveFreq, movePhase; int moveAxis;   // axis 0 x, 1 y, 2 orbit round the centre
} Wall;

enum { MODE_VS, MODE_COOP, MODE_HOCKEY, MODE_BREAKOUT };
enum { PH_COUNTDOWN, PH_FIGHT, PH_ROUNDEND, PH_MATCHEND, PH_WAVEINTRO, PH_WAVECLEAR, PH_GAMEOVER };

typedef struct {
    int mode;
    bool attract;
    Player pl[2];
    Bullet bullets[MAX_BULLETS];
    Enemy en[MAX_ENEMIES];
    PowerUp pu[MAX_POWERUPS];
    float puTimer;
    Wall walls[MAX_WALLS]; int nWalls; int arena;
    bool hasWell; float wellPulse;
    Color accent;
    float time, roundTime;
    int phase; float phaseT;
    // versus
    int round, firstTo, lastWinner;
    float stormInset; bool stormWarned;
    // coop
    int wave, mult, multKills, lives, toSpawn, groupLeft, groupType;
    long score, nextLife;
    float spawnT, groupT;
    Vector2 groupPos;
    int waveKills;
    bool newHi;
    int map, nextMap, mapPhase; float mapT;   // co-op map rotation (mapPhase 0 idle, 1 sinking, 2 rising)
    bool zoneMap; float tetherZap;
    bool bossSpawned, miniSpawned; int bossVolley, waveTotal;
    Color accentTarget;
    int track;              // music track for this mode/map
    // juice
    float trauma, timeScale, slowT, hitStop, zoomPunch, aberr, flashA;
    Color flashC;
    Vector2 camFocus; float camFocusW, camZoom;
    ShockFx shock[MAX_WAVES_FX];
} World;

static World W;

//------------------------------------------------------------------ app state
enum { ST_TITLE, ST_VS_SETUP, ST_COOP_SETUP, ST_SETTINGS, ST_SCORES, ST_PLAY, ST_NAME, ST_HOWTO, ST_GAMES, ST_HK_SETUP, ST_BO_SETUP, ST_JUKEBOX };
typedef struct {
    int state, prevState;
    int sel;
    bool paused; int pauseSel;
    bool quit;
    float t;
    float quitHold;
    int endSel;
    // name entry
    char name[4]; int nameCur; int namePos;
    float menuAnim;
    int fps;
    bool testMode; int testFrames; int testShotEvery;
    bool windowed;
    float renderScale, autoScale;
    float cpuMs, frameMs; double frameStart;
    int autoFrames; double autoAccum, autoCpu;
    float musicIntensity;
    int nameTable;          // high score table being entered
    char name2[4]; int namePos2; bool nameDone[2]; bool nameTwo;
    int page;               // how-to / scores page
    int gameSel;            // game picker
    float attractT; int attractMode;
    int jukeSel;
    char msg[96]; float msgT;
} App;
static App A;

// forward decls used across files
static void PlaySfx(int id, float vol, float pitch);
static void Rumble(int dev, float lo, float hi, int ms);
static void SaveData(void);
static void ShowMsg(const char *s);

#endif
