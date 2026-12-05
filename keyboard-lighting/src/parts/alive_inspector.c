/* Concise checked activity and animation state, never a fabricated neural
   diagram or a claim to measure human emotion. */
static void AliveTraceText(HDC dc, RECT r, const wchar_t *text, COLORREF colour) {
    SetTextColor(dc, colour);
    DrawTextW(dc, text, -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
}

static void AliveTraceBar(uint32_t *px, int W, int H, RECT r, int value, BOOL signedValue,
                          int clipTop, int clipBottom) {
    SmoothRoundRect(px, W, H, &r, 2.0f, COL_PILL_MUTED, COL_PILL_MUTED, clipTop, clipBottom);
    int width = r.right - r.left;
    RECT fill = r;
    if (signedValue) {
        int zero = r.left + width / 2;
        int end = zero + value * (width / 2) / 1000;
        fill.left = value < 0 ? end : zero;
        fill.right = value < 0 ? zero : end;
        RECT axis = {zero, r.top - 1, zero + 1, r.bottom + 1};
        SmoothRoundRect(px, W, H, &axis, 0.0f, COL_MUTED, COL_MUTED, clipTop, clipBottom);
    } else fill.right = r.left + width * value / 1000;
    if (fill.right > fill.left)
        SmoothRoundRect(px, W, H, &fill, 2.0f, value < 0 ? COL_WARN : COL_ACCENT,
                        value < 0 ? COL_WARN : COL_ACCENT, clipTop, clipBottom);
}

/* Inverse of the Alive-only sampling map; drawing is never lamp calibration. */
static int AliveBarPosition(int u, int front, BOOL loop) {
    if (loop) {
        int value = u + front - 500;
        if (value < 0) value += 1000;
        else if (value >= 1000) value -= 1000;
        return value;
    }
    return u <= 500 ? (2*u*front+500)/1000 : front+(2*(1000-front)*(u-500)+500)/1000;
}

/* A coordinate lane, not a reconstruction of lamp output or a measured
   physical front. The same checked trace feeds the activity card below. */
static BOOL AlivePositionCurrent(int output) {
    const GroupCfg *cfg=output?&g_cfg.bar:&g_cfg.kbd;
    const AliveGroupTrace *g=&g_aliveTrace.group[output];
    int owner=g_cfg.kbd.on && !strcmp(kEffects[g_cfg.kbd.effectIdx].token,"alive") ? 1 :
              g_cfg.bar.on && !strcmp(kEffects[g_cfg.bar.effectIdx].token,"alive") ? 2 : 0;
    int expected=output?8:0;
    return !g_wantOff && g_aliveTraceLive && owner && g_aliveTrace.owner==owner &&
           (g->flags&1) && (g->flags&14)==expected && cfg->on &&
           cfg->brightness>0 && g_cfg.masterBrightness>0;
}

static BOOL FacePositionCurrent(int output) {
    const GroupCfg *cfg=output?&g_cfg.bar:&g_cfg.kbd;
    BOOL alive=(g_cfg.kbd.on && !strcmp(kEffects[g_cfg.kbd.effectIdx].token,"alive")) ||
               (g_cfg.bar.on && !strcmp(kEffects[g_cfg.bar.effectIdx].token,"alive"));
    return !g_wantOff && !alive && g_faceTraceLive && g_aliveTraceLive && !g_aliveTrace.owner &&
           g_cfg.inputs.camera && g_cfg.inputs.headTracking && (g_faceTrace.mask&(1<<output)) && g_faceTrace.ready &&
           cfg->on && !strcmp(kEffects[cfg->effectIdx].token,"facetrack") && cfg->brightness>0 && g_cfg.masterBrightness>0;
}

static void DrawAlivePosition(HDC dc,uint32_t *px,int W,int H,RECT area,
                              HFONT font,int output,int dpi,int clipTop,int clipBottom) {
    SelectObject(dc,font);
    RECT caption={area.left,area.top,area.right,area.top+S(20,dpi)};
    BOOL face=FacePositionCurrent(output);
    if (!AlivePositionCurrent(output) && !face) {
        const GroupCfg *cfg=output?&g_cfg.bar:&g_cfg.kbd;
        BOOL selected=!strcmp(kEffects[cfg->effectIdx].token,"facetrack");
        AliveTraceText(dc,caption,selected ? (output?L"Bar path: no current Face Tracking position.":L"Keyboard width: no current Face Tracking position.") :
            (output?L"Bar path: no current Alive position (Off / stale).":L"Keyboard width: no current Alive position (Off / stale)."),COL_MUTED);
        return; /* Off, stale or a previous owner never leaves moving markers. */
    }
    const AliveGroupTrace *g=&g_aliveTrace.group[output];
    int p=face?g_faceTrace.position:g->position,goal=face?g_faceTrace.goal:g->goal;
    if(face && output==1) { p=250+p/2;goal=250+goal/2; }
    if(output==1) {
        p=AliveBarPosition(p,g_aliveTrace.barFront,TRUE);
        goal=AliveBarPosition(goal,g_aliveTrace.barFront,TRUE);
    }
    wchar_t line[224];
    _snwprintf(line,223,L"%s: Current (blue) %d%%  |  Destination (gold ring) %d%%",
        output==1?L"Bar path":L"Keyboard width",(p+5)/10,(goal+5)/10);
    AliveTraceText(dc,caption,line,COL_TEXT);
    RECT track={area.left+S(9,dpi),area.top+S(31,dpi),area.right-S(9,dpi),area.top+S(35,dpi)};
    SmoothRoundRect(px,W,H,&track,2.0f,COL_IDLE_SLATE,COL_IDLE_SLATE,clipTop,clipBottom);
    float cy=(float)((track.top+track.bottom)/2);
    float gx=(float)(track.left+(track.right-track.left)*goal/1000);
    float cx=(float)(track.left+(track.right-track.left)*p/1000);
    SmoothCircle(px,W,H,gx,cy,(float)S(8,dpi),COL_CARD,COL_WARN,clipTop,clipBottom);
    SmoothCircle(px,W,H,cx,cy,(float)S(4,dpi),COL_ACCENT,COL_ACCENT,clipTop,clipBottom);
    RECT legend={area.left,area.top+S(46,dpi),area.right,area.top+S(66,dpi)};
    if(output==1) _snwprintf(line,223,L"Loop seam: 0 = 100%%. Front anchor: %d%% (not measured).",(g_aliveTrace.barFront+5)/10);
    else _snwprintf(line,223,L"Left 0%% / centre 50%% / right 100%%. Animation centre, not individual lamps.");
    AliveTraceText(dc,legend,line,COL_MUTED);
}

/* One checked shared decision, not the selected settings tab and never the
   network's internal activations. Both output lanes remain independently gated. */
static void DrawAliveInspector(HDC dc,uint32_t *px,int W,int H,RECT area,
                                HFONT titleFont,HFONT font,int dpi,int clipTop,int clipBottom) {
    int left=area.left,right=area.right,y=area.top;
    SelectObject(dc,titleFont);
    RECT title={left,y,right,y+S(24,dpi)};
    BOOL selectedAlive=(g_cfg.kbd.on && !strcmp(kEffects[g_cfg.kbd.effectIdx].token,"alive")) ||
                       (g_cfg.bar.on && !strcmp(kEffects[g_cfg.bar.effectIdx].token,"alive"));
    BOOL faceOnly=!selectedAlive && ((g_cfg.kbd.on && !strcmp(kEffects[g_cfg.kbd.effectIdx].token,"facetrack")) ||
                                    (g_cfg.bar.on && !strcmp(kEffects[g_cfg.bar.effectIdx].token,"facetrack")));
    AliveTraceText(dc,title,faceOnly?L"Face Tracking only":L"Alive activity",COL_TEXT);
    SelectObject(dc,font);
    int output=AlivePositionCurrent(0)?0:AlivePositionCurrent(1)?1:-1;
    RECT subtitle={left,y+S(28,dpi),right,y+S(50,dpi)};
    if(output<0 && faceOnly) {
        BOOL current=FacePositionCurrent(0) || FacePositionCurrent(1);
        AliveTraceText(dc,subtitle,!g_cfg.inputs.camera || !g_cfg.inputs.headTracking ?
            L"Enable Camera + face position in Inputs (separate opt-in)." : !current ?
            L"Waiting for a fresh face / engine. No invented movement." : g_faceTrace.tracked ?
            L"Following face position only (not identity or gaze)." : L"Holding last position - no fresh face.",COL_TELEMETRY);
        RECT note={left,y+S(54,dpi),right,y+S(80,dpi)};
        AliveTraceText(dc,note,L"Own output palettes. No roaming, sleep, Energy / Interest or sound reaction.",COL_MUTED);
        RECT keysLane={left,y+S(122,dpi),right,y+S(188,dpi)};
        RECT barLane={left,y+S(194,dpi), right,y+S(260,dpi)};
        DrawAlivePosition(dc, px, W, H, keysLane, font, 0, dpi, clipTop, clipBottom);
        DrawAlivePosition(dc, px, W, H, barLane, font, 1, dpi, clipTop, clipBottom);
        RECT limits={left,y+S(264,dpi),right,y+S(288,dpi)};
        AliveTraceText(dc,limits,L"Camera Mirror sets direction once. Bar follows across the front half.",COL_MUTED);
        return;
    }
    if(output<0) {
        AliveTraceText(dc,subtitle,L"No current Alive activity.",COL_MUTED);
        RECT note={left,y+S(54,dpi),right,y+S(80,dpi)};
        AliveTraceText(dc,note,L"Select Alive on either enabled output. Off / stale data stays blank.",COL_MUTED);
        return;
    }
    const AliveGroupTrace *g=&g_aliveTrace.group[output];
    int owner=g_aliveTrace.owner;
    const wchar_t *modes[]={L"Off",L"Resting",L"Playing",L"Tracking",L"Listening"};
    const wchar_t *listening[]={L"gentle sway",L"rhythm following",L"startled recoil"};
    wchar_t line[224];
    if(g->mode==4 && !g->stage)
        _snwprintf(line,223,L"Doing: Listening - %s | Shared palette: %s",listening[g_aliveTrace.listeningStyle],owner==1?L"Keys":L"Bar");
    else _snwprintf(line,223,L"Doing: %s | One shared creature / palette: %s",g->stage?L"Resting":modes[g->mode],owner==1?L"Keys":L"Bar");
    AliveTraceText(dc,subtitle,line,COL_TELEMETRY);
    const wchar_t *stages[]={L"Awake",L"Drowsy - breathing in place",L"Light sleep - breathing in place",
                             L"Deep sleep - breathing in place",L"Waking - easing back to activity"};
    const wchar_t *headStates[]={L"Off",L"opening",L"searching",L"tracked",L"unavailable",L"paused",L"stopping",L"acquiring",L"stale"};
    if(!g->stage && g->target==7 && g_aliveTrace.headState==3)
        _snwprintf(line,223,L"State: Awake | Tracking face position: x %d%% (age %dms), not identity or gaze.",(g_aliveTrace.headX+5)/10,g_aliveTrace.headAge);
    else if(!g->stage)
        _snwprintf(line,223,L"State: Awake | Camera target: %s | Focus: %s",headStates[g_aliveTrace.headState],
            g->target>=3&&g->target<=6?L"camera movement":g->target==2?L"sound (not directional)":L"none");
    else _snwprintf(line,223,L"State: %s",stages[g->stage]);
    RECT state={left,y+S(52,dpi),right,y+S(74,dpi)};
    AliveTraceText(dc,state,line,COL_TELEMETRY);
    const wchar_t *names[]={L"Energy",L"Interest"};
    int values[]={g->energy,g_aliveTrace.engagement};
    int meterWidth=(right-left-S(16,dpi))/2;
    for(int i=0;i<2;i++) {
        int x=left+i*(meterWidth+S(16,dpi)),row=y+S(80,dpi);
        RECT label={x,row,x+meterWidth,row+S(20,dpi)};
        _snwprintf(line,223,L"%s: %d%%",names[i],(values[i]+5)/10);
        AliveTraceText(dc,label,line,COL_TEXT);
        RECT meter={x,row+S(24,dpi),x+meterWidth,row+S(32,dpi)};
        AliveTraceBar(px,W,H,meter,values[i],FALSE,clipTop,clipBottom);
    }
    RECT keysLane={left,y+S(122,dpi),right,y+S(188,dpi)};
    RECT barLane={left,y+S(194,dpi),right,y+S(260,dpi)};
    DrawAlivePosition(dc,px,W,H,keysLane,font,0,dpi,clipTop,clipBottom);
    DrawAlivePosition(dc,px,W,H,barLane,font,1,dpi,clipTop,clipBottom);
    const wchar_t *reasons[]={L"starting",L"current inputs suit this action",L"staying with the current activity",
        L"interest faded / time to change",L"brief target loss",L"target lost",L"low animation energy",
        L"quiet night / lower energy",L"recovering energy",L"meaningful signal interrupted rest",
        L"energy recovered",L"input switched Off",L"settling after interruption",L"strong new signal"};
    _snwprintf(line,223,L"Why: %s",reasons[g->reason]);
    RECT reason={left,y+S(264,dpi),right,y+S(285,dpi)};
    AliveTraceText(dc,reason,line,COL_TELEMETRY);
    RECT note={left,y+S(288,dpi),right,y+S(309,dpi)};
    BOOL peerFace=!strcmp(kEffects[g_cfg.kbd.effectIdx].token,"facetrack") || !strcmp(kEffects[g_cfg.bar.effectIdx].token,"facetrack");
    AliveTraceText(dc,note,peerFace?L"Alive links both outputs. Choose non-Alive on both selectors for face-only.":
        L"Animation state, not human emotion. Off/brightness limits stay in control.",COL_MUTED);
}
