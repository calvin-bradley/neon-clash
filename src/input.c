// NEON CLASH - input: SDL game controllers (hot-plug), raw joystick fallback, keyboard

static float Dead(float v, float dz) { if (fabsf(v) < dz) return 0; return (v - (v > 0 ? dz : -dz)) / (1.0f - dz); }

static Vector2 RadialDead(Vector2 v, float dz) {
    float m = Vector2Length(v);
    if (m < dz) return V2(0, 0);
    float nm = (m - dz) / (1.0f - dz); if (nm > 1) nm = 1;
    return Vector2Scale(v, nm / m);
}

static bool PadHasId(SDL_JoystickID id) {
    for (int i = 0; i < DEV_KB; i++) if (pads[i].active && pads[i].id == id) return true;
    return false;
}

static void InputScan(void) {
    // drop detached
    for (int i = 0; i < DEV_KB; i++) {
        Pad *p = &pads[i];
        if (!p->active) continue;
        bool attached = p->gc ? SDL_GameControllerGetAttached(p->gc) : (p->js ? SDL_JoystickGetAttached(p->js) : false);
        if (!attached) {
            if (p->gc) SDL_GameControllerClose(p->gc);
            else if (p->js) SDL_JoystickClose(p->js);
            memset(p, 0, sizeof(*p));
        }
    }
    // add new
    int n = SDL_NumJoysticks();
    for (int d = 0; d < n; d++) {
        SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(d);
        if (id < 0 || PadHasId(id)) continue;
        int slot = -1;
        for (int i = 0; i < DEV_KB; i++) if (!pads[i].active) { slot = i; break; }
        if (slot < 0) break;
        Pad *p = &pads[slot];
        memset(p, 0, sizeof(*p));
        if (SDL_IsGameController(d)) {
            p->gc = SDL_GameControllerOpen(d);
            if (!p->gc) continue;
            snprintf(p->name, sizeof(p->name), "%s", SDL_GameControllerName(p->gc) ? SDL_GameControllerName(p->gc) : "Controller");
        } else {
            p->js = SDL_JoystickOpen(d);
            if (!p->js) continue;
            snprintf(p->name, sizeof(p->name), "%s", SDL_JoystickName(p->js) ? SDL_JoystickName(p->js) : "Joystick");
        }
        p->id = id;
        p->active = true;
        TraceLog(LOG_INFO, "NEONCLASH: pad slot %d <- %s (%s)", slot, p->name, p->gc ? "gamecontroller" : "raw joystick");
    }
    pads[DEV_KB].active = true;
    snprintf(pads[DEV_KB].name, sizeof(pads[DEV_KB].name), "Keyboard");
}

static void ReadGameController(Pad *p, PadRaw *r) {
    SDL_GameController *gc = p->gc;
    #define AX(a) (SDL_GameControllerGetAxis(gc, a) / 32767.0f)
    #define BT(b) (SDL_GameControllerGetButton(gc, b) != 0)
    r->move = RadialDead(V2(AX(SDL_CONTROLLER_AXIS_LEFTX), AX(SDL_CONTROLLER_AXIS_LEFTY)), 0.22f);
    Vector2 aim = V2(AX(SDL_CONTROLLER_AXIS_RIGHTX), AX(SDL_CONTROLLER_AXIS_RIGHTY));
    r->aimMag = Vector2Length(aim);
    r->aim = r->aimMag > 0.001f ? Vector2Scale(aim, 1.0f / r->aimMag) : V2(0, 0);
    if (r->aimMag > 1) r->aimMag = 1;
    r->btn[BTN_A] = BT(SDL_CONTROLLER_BUTTON_A);
    r->btn[BTN_B] = BT(SDL_CONTROLLER_BUTTON_B);
    r->btn[BTN_X] = BT(SDL_CONTROLLER_BUTTON_X);
    r->btn[BTN_Y] = BT(SDL_CONTROLLER_BUTTON_Y);
    r->btn[BTN_LB] = BT(SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
    r->btn[BTN_RB] = BT(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
    r->btn[BTN_START] = BT(SDL_CONTROLLER_BUTTON_START);
    r->btn[BTN_BACK] = BT(SDL_CONTROLLER_BUTTON_BACK);
    r->btn[BTN_GUIDE] = BT(SDL_CONTROLLER_BUTTON_GUIDE);
    r->btn[BTN_UP] = BT(SDL_CONTROLLER_BUTTON_DPAD_UP);
    r->btn[BTN_DOWN] = BT(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
    r->btn[BTN_LEFT] = BT(SDL_CONTROLLER_BUTTON_DPAD_LEFT);
    r->btn[BTN_RIGHT] = BT(SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
    r->btn[BTN_LT] = AX(SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 0.35f;
    r->btn[BTN_RT] = AX(SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 0.35f;
    #undef AX
    #undef BT
}

static void ReadRawJoystick(Pad *p, PadRaw *r) {
    SDL_Joystick *js = p->js;
    int na = SDL_JoystickNumAxes(js), nb = SDL_JoystickNumButtons(js);
    float ax[6] = { 0 };
    for (int i = 0; i < na && i < 6; i++) ax[i] = SDL_JoystickGetAxis(js, i) / 32767.0f;
    r->move = RadialDead(V2(ax[0], ax[1]), 0.25f);
    Vector2 aim = na >= 5 ? V2(ax[3], ax[4]) : V2(ax[2], ax[3]);
    r->aimMag = Vector2Length(aim);
    r->aim = r->aimMag > 0.001f ? Vector2Scale(aim, 1.0f / r->aimMag) : V2(0, 0);
    if (r->aimMag > 1) r->aimMag = 1;
    int map[8] = { BTN_A, BTN_B, BTN_X, BTN_Y, BTN_LB, BTN_RB, BTN_BACK, BTN_START };
    for (int i = 0; i < 8 && i < nb; i++) r->btn[map[i]] = SDL_JoystickGetButton(js, i) != 0;
    if (SDL_JoystickNumHats(js) > 0) {
        Uint8 h = SDL_JoystickGetHat(js, 0);
        r->btn[BTN_UP] = h & SDL_HAT_UP; r->btn[BTN_DOWN] = h & SDL_HAT_DOWN;
        r->btn[BTN_LEFT] = h & SDL_HAT_LEFT; r->btn[BTN_RIGHT] = h & SDL_HAT_RIGHT;
    }
}

static void ReadKeyboard(PadRaw *r) {
    Vector2 m = V2(0, 0);
    if (IsKeyDown(KEY_A)) m.x -= 1; if (IsKeyDown(KEY_D)) m.x += 1;
    if (IsKeyDown(KEY_W)) m.y -= 1; if (IsKeyDown(KEY_S)) m.y += 1;
    if (Vector2Length(m) > 0) m = Vector2Normalize(m);
    r->move = m;
    Vector2 a = V2(0, 0);
    if (IsKeyDown(KEY_LEFT)) a.x -= 1; if (IsKeyDown(KEY_RIGHT)) a.x += 1;
    if (IsKeyDown(KEY_UP)) a.y -= 1; if (IsKeyDown(KEY_DOWN)) a.y += 1;
    r->aimMag = Vector2Length(a) > 0 ? 1.0f : 0.0f;
    r->aim = r->aimMag > 0 ? Vector2Normalize(a) : V2(0, 0);
    r->btn[BTN_A] = IsKeyDown(KEY_SPACE) || IsKeyDown(KEY_ENTER);
    r->btn[BTN_B] = IsKeyDown(KEY_BACKSPACE) || IsKeyDown(KEY_ESCAPE);
    r->btn[BTN_LB] = IsKeyDown(KEY_LEFT_SHIFT);
    r->btn[BTN_RB] = IsKeyDown(KEY_J);
    r->btn[BTN_START] = IsKeyDown(KEY_ESCAPE) || IsKeyDown(KEY_P);
    r->btn[BTN_UP] = IsKeyDown(KEY_W) || IsKeyDown(KEY_UP);
    r->btn[BTN_DOWN] = IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN);
    r->btn[BTN_LEFT] = IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT);
    r->btn[BTN_RIGHT] = IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT);
}

static void InputUpdate(float dt) {
    static int scanTimer = 0;
    if (scanTimer-- <= 0) { InputScan(); scanTimer = 30; }
    for (int i = 0; i < NUM_DEV; i++) {
        Pad *p = &pads[i];
        p->prev = p->cur;
        memset(&p->cur, 0, sizeof(p->cur));
        for (int k = 0; k < 4; k++) p->navEv[k] = false;
        if (!p->active) continue;
        if (i == DEV_KB) ReadKeyboard(&p->cur);
        else if (p->gc) ReadGameController(p, &p->cur);
        else if (p->js) ReadRawJoystick(p, &p->cur);
        // menu navigation with auto repeat (dpad or left stick)
        bool dir[4] = {
            p->cur.btn[BTN_UP] || p->cur.move.y < -0.55f,
            p->cur.btn[BTN_DOWN] || p->cur.move.y > 0.55f,
            p->cur.btn[BTN_LEFT] || p->cur.move.x < -0.55f,
            p->cur.btn[BTN_RIGHT] || p->cur.move.x > 0.55f };
        if (i == DEV_KB) { // keyboard: only real key presses, not held move vector
            dir[0] = p->cur.btn[BTN_UP]; dir[1] = p->cur.btn[BTN_DOWN];
            dir[2] = p->cur.btn[BTN_LEFT]; dir[3] = p->cur.btn[BTN_RIGHT];
        }
        for (int k = 0; k < 4; k++) {
            if (dir[k]) {
                if (p->holdT[k] == 0) p->navEv[k] = true;
                p->holdT[k] += dt;
                if (p->holdT[k] > 0.38f) { p->navEv[k] = true; p->holdT[k] = 0.38f - 0.085f; }
            } else p->holdT[k] = 0;
        }
    }
}

static bool Pressed(int dev, int b) { return pads[dev].active && pads[dev].cur.btn[b] && !pads[dev].prev.btn[b]; }
static bool AnyPressed(int b) { for (int i = 0; i < NUM_DEV; i++) if (Pressed(i, b)) return true; return false; }
static bool AnyNav(int k) { for (int i = 0; i < NUM_DEV; i++) if (pads[i].active && pads[i].navEv[k]) return true; return false; }
static bool AnyConfirm(void) { return AnyPressed(BTN_A); }
static bool AnyBack(void) { return AnyPressed(BTN_B); }

static int CountPads(void) { int n = 0; for (int i = 0; i < DEV_KB; i++) if (pads[i].active) n++; return n; }
// Device for player slot k: k-th connected pad, then keyboard
static int DeviceForPlayer(int k) {
    int n = 0;
    for (int i = 0; i < DEV_KB; i++) if (pads[i].active) { if (n == k) return i; n++; }
    if (n == k) return DEV_KB;
    return -1;
}

static void Rumble(int dev, float lo, float hi, int ms) {
    if (!S.rumble || dev < 0 || dev >= DEV_KB || !pads[dev].active || !pads[dev].gc) return;
    SDL_GameControllerRumble(pads[dev].gc, (Uint16)(Clamp(lo, 0, 1) * 65535), (Uint16)(Clamp(hi, 0, 1) * 65535), ms);
}

// Hold BACK+START (or GUIDE+START) for one second on any pad to quit straight back to EmulationStation
static bool QuitComboHeld(void) {
    for (int i = 0; i < DEV_KB; i++) {
        if (!pads[i].active) continue;
        PadRaw *r = &pads[i].cur;
        if (r->btn[BTN_START] && (r->btn[BTN_BACK] || r->btn[BTN_GUIDE])) return true;
    }
    return false;
}
