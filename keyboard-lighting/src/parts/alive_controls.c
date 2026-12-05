/* Sensor controls never acquire camera/audio devices on the native UI thread.
   Only fresh, numeric engine status crosses the file boundary. */
static int AliveMeterValue(const char *root, const char *end, const char *name) {
    int value = JsonInt(root, end, name, -1);
    return value >= 0 && value <= 1000 ? value : -1;
}

static void PollSensorStatus(void) {
    g_sensorActivity = g_sensorSound = g_sensorMovement = -1;
    g_sensorLight = -1;
    g_sensorCamera = g_sensorMic = 0;
    wcsncpy(g_sensorText, L"Inputs idle. Camera/mic open only when enabled and needed; no recordings or uploads.", 223);
    if (g_wantOff || !IsEngineAlive()) goto update_tip;
    WIN32_FILE_ATTRIBUTE_DATA attrs;
    FILETIME now;
    if (!GetFileAttributesExW(g_sensorPath, GetFileExInfoStandard, &attrs)) goto update_tip;
    GetSystemTimeAsFileTime(&now);
    ULARGE_INTEGER a, b;
    a.LowPart = now.dwLowDateTime; a.HighPart = now.dwHighDateTime;
    b.LowPart = attrs.ftLastWriteTime.dwLowDateTime; b.HighPart = attrs.ftLastWriteTime.dwHighDateTime;
    if (a.QuadPart < b.QuadPart || a.QuadPart - b.QuadPart > 40000000ULL) goto update_tip;
    DWORD len = 0;
    char *json = ReadFileUtf8(g_sensorPath, &len);
    if (!json) goto update_tip;
    const char *end = json + len, *root = JsonRoot(json, end);
    if (root) {
        g_sensorActivity = AliveMeterValue(root, end, "Activity");
        g_sensorSound = AliveMeterValue(root, end, "Sound");
        g_sensorMovement = AliveMeterValue(root, end, "Movement");
        g_sensorCamera = JsonInt(root, end, "CameraState", 0);
        g_sensorMic = JsonInt(root, end, "MicState", 0);
        if (g_sensorCamera < 0 || g_sensorCamera > 6) g_sensorCamera = 4;
        if (g_sensorMic < 0 || g_sensorMic > 6) g_sensorMic = 4;
        int light = JsonInt(root, end, "Light", -1);
        if (g_sensorCamera == 3 && light >= 0 && light <= 1000) g_sensorLight = light;
        int factor = JsonInt(root, end, "Factor", 1000);
        if (factor < 0 || factor > 1000) factor = 1000;
        const wchar_t *states[] = {L"idle", L"opening", L"warming", L"ACTIVE", L"unavailable", L"paused", L"stopping"};
        const wchar_t *behaviours[] = {L"off", L"Resting", L"Playing", L"Tracking", L"Listening"};
        int keys = JsonInt(root, end, "KeysMode", -1), bar = JsonInt(root, end, "BarMode", -1);
        if (keys < -1 || keys > 3) keys = -1;
        if (bar < -1 || bar > 3) bar = -1;
        _snwprintf(g_sensorText, 223, L"Camera: %s | Mic: %s | Alive Keys: %s / Bar: %s | Room output: %d%% of master. Local only.",
                   states[g_sensorCamera], states[g_sensorMic], behaviours[keys + 1], behaviours[bar + 1], (factor + 5) / 10);
    }
    int head=root?JsonInt(root,end,"HeadState",0):0;
    if(head<0 || head>8) head=4;
    if (root && (head==6 || (g_cfg.inputs.camera && g_cfg.inputs.headTracking))) {
        const wchar_t *headStates[]={L"off",L"opening",L"searching",L"TRACKED",L"unavailable",L"paused",L"stopping",L"acquiring",L"stale"};
        size_t used=wcslen(g_sensorText);
        if(used<190) _snwprintf(g_sensorText+used,223-used,L" Face: %s.",headStates[head]);
    }
    free(json);
update_tip:
    /* Preserve other tray identity/behavior, but keep active capture visible. */
    _snwprintf(g_nid.szTip, 127, L"Keyboard Lighting%s%s",
               g_sensorCamera == 1 ? L" | Camera opening" : g_sensorCamera == 2 ? L" | Camera warming" :
               g_sensorCamera == 3 ? L" | Camera ACTIVE" : g_sensorCamera == 6 ? L" | Camera stopping" : L"",
               g_sensorMic == 1 ? L" | Mic opening" : g_sensorMic == 3 ? L" | Mic ACTIVE" :
               g_sensorMic == 6 ? L" | Mic stopping" : L"");
    if (g_trayVisible) { UINT flags = g_nid.uFlags; g_nid.uFlags = NIF_TIP; Shell_NotifyIconW(NIM_MODIFY, &g_nid); g_nid.uFlags = flags; }
}

static BOOL ConfirmAliveInput(HWND hwnd, BOOL camera) {
    return MessageBoxW(hwnd,
        camera ? L"Enable the first Windows camera for Alive, Face Tracking and optional room brightness?\n\n"
                 L"Prism estimates brightness and coarse left/right movement locally. No video is saved or uploaded. "
                 L"The camera/indicator may remain on while the feature is in use, including in the tray. "
                 L"Capture pauses when locked, lights are off, or the input is unused. Windows privacy settings always apply."
               : L"Enable the default Windows microphone for Alive?\n\n"
                 L"Prism reads sound energy only, locally. No audio is saved, uploaded or transcribed. "
                 L"It may remain active while Alive is running in the tray. It pauses when locked, lights are off, or unused. "
                 L"Windows privacy settings always apply.",
        L"Prism - optional sensor input", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) == IDYES;
}

static BOOL ConfirmHeadTracking(HWND hwnd) {
    return MessageBoxW(hwnd,
        L"Enable local face/head POSITION for Alive / Face Tracking?\n\n"
        L"Windows detects face rectangles in the same opted-in camera frames. The selected effect may follow horizontal position. "
        L"This is not identity recognition, gaze or head rotation. No images, face templates or history are saved or uploaded. "
        L"It needs two consistent detections; missing detection holds Face Tracking still; Alive keeps its other inputs. "
        L"It runs only while Camera and a lit Alive or Face Tracking group are enabled, including in the tray. "
        L"Camera Off, lock or unused input stops analysis. Windows privacy settings still apply.",
        L"Prism - optional face position", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) == IDYES;
}

static const int kRoomFloors[] = {0, 10, 20, 30, 50, 75};
static const int kRoomCeilings[] = {40, 60, 80, 90, 100};
static void OpenAliveMenu(HWND hwnd, RECT anchor) {
    PollSensorStatus();
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING | (g_cfg.inputs.headTracking ? MF_CHECKED : 0), IDM_SENSOR_BASE + 121,
                L"Face/head position for Alive / Face Tracking (separate opt-in; not recognition)");
    AppendMenuW(menu, MF_STRING | (g_cfg.inputs.cameraMirror ? MF_CHECKED : 0), IDM_SENSOR_BASE, L"Mirror camera left/right (selfie view)");
    AppendMenuW(menu, MF_STRING, IDM_SENSOR_BASE + 122, L"Microphone direction capability... (metadata only; no capture)");
    AppendMenuW(menu, MF_STRING | (g_cfg.inputs.clock ? MF_CHECKED : 0), IDM_SENSOR_BASE + 40, L"Use local clock for sleep preference (Computer must be on)");
    HMENU start = CreatePopupMenu(), end = CreatePopupMenu(), front = CreatePopupMenu();
    for (int n = 0; n < 24; n++) {
        wchar_t text[24]; _snwprintf(text, 23, L"%02d:00", n);
        AppendMenuW(start, MF_STRING | (g_cfg.inputs.nightStart == n ? MF_CHECKED : 0), IDM_SENSOR_BASE + 50 + n, text);
        AppendMenuW(end, MF_STRING | (g_cfg.inputs.nightEnd == n ? MF_CHECKED : 0), IDM_SENSOR_BASE + 80 + n, text);
    }
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)start, L"Night starts (local time)");
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)end, L"Night ends (same hour = no night bias)");
    for (int n = 0; n < 8; n++) {
        wchar_t text[80];_snwprintf(text, 79, L"Front at %.1f%% of existing bar path", n * 12.5);
        AppendMenuW(front, MF_STRING | (g_cfg.inputs.barFront == n * 125 ? MF_CHECKED : 0), IDM_SENSOR_BASE + 110 + n, text);
    }
    AppendMenuW(front, MF_SEPARATOR, 0, NULL);
    AppendMenuW(front, MF_STRING, IDM_SENSOR_BASE + 118, L"Move front -1% along path");
    AppendMenuW(front, MF_STRING, IDM_SENSOR_BASE + 119, L"Move front +1% along path");
    AppendMenuW(front, MF_STRING | MF_GRAYED, 0, L"Alive only. Align first palette colour to edge nearest you. Mirror makes two copies.");
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)front, L"Alive bar FRONT alignment (not lamp order)");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    for (int n = 0; n < 6; n++) {
        wchar_t text[96];
        _snwprintf(text, 95, L"Bright-room output: %d%% of master", kRoomFloors[n]);
        AppendMenuW(menu, MF_STRING | (g_cfg.inputs.floor == kRoomFloors[n] ? MF_CHECKED : 0), IDM_SENSOR_BASE + 10 + n, text);
    }
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    for (int n = 0; n < 5; n++) {
        wchar_t text[96];
        _snwprintf(text, 95, L"Dark-room output: %d%% of master", kRoomCeilings[n]);
        AppendMenuW(menu, MF_STRING | (g_cfg.inputs.ceiling == kRoomCeilings[n] ? MF_CHECKED : 0), IDM_SENSOR_BASE + 20 + n, text);
    }
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    UINT enabled = g_sensorLight >= 0 ? MF_ENABLED : MF_GRAYED;
    AppendMenuW(menu, MF_STRING | enabled, IDM_SENSOR_BASE + 30, L"Learn current camera view as DARK room");
    AppendMenuW(menu, MF_STRING | enabled, IDM_SENSOR_BASE + 31, L"Learn current camera view as BRIGHT room");
    AppendMenuW(menu, MF_STRING, IDM_SENSOR_BASE + 32, L"Reset relative light calibration (not permissions)");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, L"Camera estimate only: exposure, screen light and a covered lens can mislead.");
    POINT pt = {anchor.left, anchor.bottom + 2}; ClientToScreen(hwnd, &pt);
    TrackPopupMenu(menu, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
    DestroyMenu(menu);
}

static void HandleAliveMenu(HWND hwnd, int command) {
    if (command == 122) { OpenMicrophoneProbe(hwnd); return; }
    SensorCfg *s = &g_cfg.inputs;
    if (command == 0) s->cameraMirror = !s->cameraMirror;
    else if (command >= 10 && command < 16) s->floor = kRoomFloors[command - 10];
    else if (command >= 20 && command < 25) s->ceiling = kRoomCeilings[command - 20];
    else if (command == 30 || command == 31) {
        PollSensorStatus();
        if (g_sensorLight < 0) return;
        int dark = command == 30 ? g_sensorLight : s->dark;
        int bright = command == 31 ? g_sensorLight : s->bright;
        if (bright - dark < 50) {
            MessageBoxW(hwnd, L"The bright-room reading must exceed the dark-room reading by at least 5%. "
                        L"Camera auto-exposure may hide room changes. Try a different view; manual brightness remains available.",
                        L"Relative camera calibration", MB_OK | MB_ICONINFORMATION);
            return;
        }
        s->dark = dark; s->bright = bright;
    } else if (command == 32) { s->dark = 100; s->bright = 800; }
    else if (command == 121) {
        if (!s->headTracking) {
            if (!ConfirmHeadTracking(hwnd)) return;
            if (!s->camera && !ConfirmAliveInput(hwnd, TRUE)) return;
            s->camera = TRUE;
        }
        s->headTracking = !s->headTracking;
    }
    else if (command == 40) s->clock = !s->clock;
    else if (command >= 50 && command < 74) s->nightStart = command - 50;
    else if (command >= 80 && command < 104) s->nightEnd = command - 80;
    else if (command >= 110 && command < 118) s->barFront = (command - 110) * 125;
    else if (command == 118 || command == 119) s->barFront = (s->barFront + (command == 118 ? 990 : 10)) % 1000;
    else return;
    NormalizeSensorCfg(s);
    FlushLiveApply(); InvalidateRect(hwnd, NULL, FALSE);
}

static void HandleAliveControl(HWND hwnd, int kind, RECT anchor) {
    SensorCfg *s = &g_cfg.inputs;
    if (kind == HIT_INPUT_COMPUTER) s->computer = !s->computer;
    else if (kind == HIT_INPUT_PLAYBACK) s->playback = !s->playback;
    else if (kind == HIT_INPUT_MIC) {
        if (!s->microphone && !ConfirmAliveInput(hwnd, FALSE)) return;
        s->microphone = !s->microphone;
    } else if (kind == HIT_INPUT_CAMERA) {
        if (!s->camera && !ConfirmAliveInput(hwnd, TRUE)) return;
        s->camera = !s->camera;
        if (!s->camera) { s->automatic = FALSE; s->headTracking = FALSE; }
    } else if (kind == HIT_INPUT_AUTO) {
        if (!s->automatic && !s->camera) {
            if (!ConfirmAliveInput(hwnd, TRUE)) return;
            s->camera = TRUE;
        }
        s->automatic = !s->automatic;
    } else if (kind == HIT_INPUT_OPTIONS) { OpenAliveMenu(hwnd, anchor); return; }
    FlushLiveApply(); InvalidateRect(hwnd, NULL, FALSE);
}
