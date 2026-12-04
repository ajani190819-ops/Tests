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
static BOOL AlivePositionCurrent(void) {
    const GroupCfg *cfg=CurGroup();
    const AliveGroupTrace *g=&g_aliveTrace.group[g_tab==1?1:0];
    int owner=g_cfg.kbd.on && !strcmp(kEffects[g_cfg.kbd.effectIdx].token,"alive") ? 1 :
              g_cfg.bar.on && !strcmp(kEffects[g_cfg.bar.effectIdx].token,"alive") ? 2 : 0;
    int expected=g_tab==1?8:0;
    return !g_wantOff && g_aliveTraceLive && owner && g_aliveTrace.owner==owner &&
           (g->flags&1) && (g->flags&14)==expected && cfg->on &&
           cfg->brightness>0 && g_cfg.masterBrightness>0;
}

static void DrawAlivePosition(HDC dc,uint32_t *px,int W,int H,RECT area,
                              HFONT font,int dpi,int clipTop,int clipBottom) {
    SelectObject(dc,font);
    RECT caption={area.left,area.top,area.right,area.top+S(20,dpi)};
    if (!AlivePositionCurrent()) {
        AliveTraceText(dc,caption,L"Position / destination: no current Alive activity for this output.",COL_MUTED);
        return; /* Off, stale or a previous owner never leaves moving markers. */
    }
    const AliveGroupTrace *g=&g_aliveTrace.group[g_tab==1?1:0];
    int p=g->position,goal=g->goal;
    if(g_tab==1) {
        p=AliveBarPosition(p,g_aliveTrace.barFront,TRUE);
        goal=AliveBarPosition(goal,g_aliveTrace.barFront,TRUE);
    }
    wchar_t line[224];
    _snwprintf(line,223,L"%s: Current (blue) %d%%  |  Destination (gold ring) %d%%",
        g_tab==1?L"Bar path":L"Keyboard width",(p+5)/10,(goal+5)/10);
    AliveTraceText(dc,caption,line,COL_TEXT);
    RECT track={area.left+S(9,dpi),area.top+S(31,dpi),area.right-S(9,dpi),area.top+S(35,dpi)};
    SmoothRoundRect(px,W,H,&track,2.0f,COL_IDLE_SLATE,COL_IDLE_SLATE,clipTop,clipBottom);
    float cy=(float)((track.top+track.bottom)/2);
    float gx=(float)(track.left+(track.right-track.left)*goal/1000);
    float cx=(float)(track.left+(track.right-track.left)*p/1000);
    SmoothCircle(px,W,H,gx,cy,(float)S(8,dpi),COL_CARD,COL_WARN,clipTop,clipBottom);
    SmoothCircle(px,W,H,cx,cy,(float)S(4,dpi),COL_ACCENT,COL_ACCENT,clipTop,clipBottom);
    RECT legend={area.left,area.top+S(46,dpi),area.right,area.top+S(66,dpi)};
    if(g_tab==1) _snwprintf(line,223,L"Loop seam: 0 = 100%%. Front anchor: %d%% (not measured).",(g_aliveTrace.barFront+5)/10);
    else _snwprintf(line,223,L"Left 0%% / centre 50%% / right 100%%. Animation centre, not individual lamps.");
    AliveTraceText(dc,legend,line,COL_MUTED);
}

/* The default view is the creature, not the network's internal activations.
   Both gauges come from the same checked live decision snapshot. */
static void DrawAliveInspector(HDC dc, uint32_t *px, int W, int H, RECT area,
                                HFONT titleFont, HFONT font, HFONT buttonFont,
                                int dpi, int clipTop, int clipBottom) {
    int left=area.left,right=area.right,y=area.top;
    SelectObject(dc,titleFont);
    RECT title={left,y,right-S(142,dpi),y+S(24,dpi)};
    AliveTraceText(dc,title,L"Alive activity",COL_TEXT);
    for(int z=0;z<2;z++) {
        RECT tab={right-S(136-70*z,dpi),y,right-S(72-70*z,dpi),y+S(24,dpi)};
        int hit=g_hitCount;AddHit(tab,z==0?HIT_TAB_KBD:HIT_TAB_BAR,0);
        DrawSuiteBtn(dc,px,W,H,buttonFont,tab,z==0?L"Keys":L"Bar",g_tab==z?1:0,g_hoverIdx==hit,dpi,clipTop,clipBottom);
    }
    SelectObject(dc,font);
    const GroupCfg *cfg=CurGroup();
    const AliveGroupTrace *g=&g_aliveTrace.group[g_tab==0?0:1];
    int owner=g_cfg.kbd.on && !strcmp(kEffects[g_cfg.kbd.effectIdx].token,"alive") ? 1 :
              g_cfg.bar.on && !strcmp(kEffects[g_cfg.bar.effectIdx].token,"alive") ? 2 : 0;
    int expected=g_tab==1?8:0;
    BOOL active=g_aliveTraceLive && owner && g_aliveTrace.owner==owner && (g->flags&1) &&
                (g->flags&14)==expected && cfg->on && cfg->brightness>0 && g_cfg.masterBrightness>0;
    RECT subtitle={left,y+S(28,dpi),right,y+S(50,dpi)};
    if(!active) {
        AliveTraceText(dc,subtitle,L"No current Alive activity for this output.",COL_MUTED);
        RECT note={left,y+S(54,dpi),right,y+S(80,dpi)};
        AliveTraceText(dc,note,L"Select Alive on either enabled output. Off / stale data stays blank.",COL_MUTED);
        return;
    }
    const wchar_t *modes[]={L"Off",L"Resting",L"Playing",L"Tracking",L"Listening"};
    const wchar_t *listening[]={L"gentle sway",L"rhythm following",L"startled recoil"};
    wchar_t line[224];
    if(g->mode==4 && !g->stage)
        _snwprintf(line,223,L"Doing: Listening - %s | Shared palette: %s",listening[g_aliveTrace.listeningStyle],owner==1?L"Keys":L"Bar");
    else _snwprintf(line,223,L"Doing: %s | One shared creature / palette: %s",g->stage?L"Resting":modes[g->mode],owner==1?L"Keys":L"Bar");
    AliveTraceText(dc,subtitle,line,COL_TELEMETRY);
    const wchar_t *names[]={L"Energy",L"Interest"};
    int values[]={g->energy,g_aliveTrace.engagement};
    for(int i=0;i<2;i++) {
        int row=y+S(56+i*42,dpi);
        RECT label={left,row,right,row+S(20,dpi)};
        _snwprintf(line,223,L"%s: %d%%",names[i],(values[i]+5)/10);
        AliveTraceText(dc,label,line,COL_TEXT);
        RECT meter={left,row+S(24,dpi),right,row+S(32,dpi)};
        AliveTraceBar(px,W,H,meter,values[i],FALSE,clipTop,clipBottom);
    }
    const wchar_t *reasons[]={L"starting",L"current inputs suit this action",L"staying with the current activity",
        L"interest faded / time to change",L"brief target loss",L"target lost",L"low animation energy",
        L"quiet night / lower energy",L"recovering energy",L"meaningful signal interrupted rest",
        L"energy recovered",L"input switched Off",L"settling after interruption",L"strong new signal"};
    _snwprintf(line,223,L"Why: %s",reasons[g->reason]);
    RECT reason={left,y+S(186,dpi),right,y+S(207,dpi)};
    AliveTraceText(dc,reason,line,COL_TELEMETRY);
    _snwprintf(line,223,L"Sound gate: %d%% | Rhythm cue: %d%%. Background / brief spikes are filtered.",
        (g_aliveTrace.soundLevel+5)/10,(g_aliveTrace.rhythm+5)/10);
    RECT interestNote={left,y+S(142,dpi),right,y+S(174,dpi)};
    AliveTraceText(dc,interestNote,L"Interest = stimulation minus repetition. Energy = capacity to keep going.",COL_MUTED);
    RECT audio={left,y+S(210,dpi),right,y+S(231,dpi)};
    AliveTraceText(dc,audio,line,COL_MUTED);
    const wchar_t *headStates[]={L"Off",L"opening",L"searching",L"tracked",L"unavailable",L"paused",L"stopping",L"acquiring",L"stale"};
    if(g->target==7 && g_aliveTrace.headState==3)
        _snwprintf(line,223,L"Tracking face position: x %d%% (age %dms), not identity or gaze.",(g_aliveTrace.headX+5)/10,g_aliveTrace.headAge);
    else _snwprintf(line,223,L"Camera target: %s | Focus: %s",headStates[g_aliveTrace.headState],
        g->target>=3&&g->target<=6?L"camera movement":g->target==2?L"sound (not directional)":L"none");
    RECT head={left,y+S(234,dpi),right,y+S(255,dpi)};
    AliveTraceText(dc,head,line,COL_TELEMETRY);
    int position=g_tab==1?AliveBarPosition(g->position,g_aliveTrace.barFront,TRUE):g->position;
    _snwprintf(line,223,L"Head: %d%% of %s. Keyboard centre and bar front are mapped separately.",(position+5)/10,g_tab==1?L"bar path":L"keyboard width");
    RECT geometry={left,y+S(258,dpi),right,y+S(279,dpi)};
    AliveTraceText(dc,geometry,line,COL_MUTED);
    RECT note={left,y+S(282,dpi),right,y+S(303,dpi)};
    AliveTraceText(dc,note,L"Animation state, not human emotion. Off/brightness limits stay in control.",COL_MUTED);
}
