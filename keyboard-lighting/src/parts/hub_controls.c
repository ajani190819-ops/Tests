/* Native owner adapter: no second HID engine, sensor source, preset writer or
   rounded master echo. Advanced/input/consent controls stay in the native UI. */
#define SC_SERVER
#include "../../../shared/win32/suite_control.h"
static ScServer g_controlServer;

static int ControlEffectAllowed(int effect) {
    /* Only procedural effects: no microphone, loopback, camera, screen,
       tracking or new computer-input subscription can be enabled by Hub. */
    if (effect<0 || effect>=EFFECT_COUNT) return 0;
    const char *safe[]={"gradient","rainbow","wave","comet","scanner","breathe","pulse",
        "fire","static","cycle","strobe","stars","ripple","aurora"};
    for (size_t i=0;i<sizeof(safe)/sizeof(safe[0]);i++)
        if (!strcmp(kEffects[effect].token,safe[i])) return 1;
    return 0;
}
/* Even raising brightness or restarting a stopped engine can resume an
   already consented input. This first shared page must not activate it. */
static int ControlInputsNativeOnly(void) {
    return g_cfg.inputs.camera || g_cfg.inputs.microphone || g_cfg.inputs.playback || g_cfg.inputs.automatic ||
        !ControlEffectAllowed(g_cfg.kbd.effectIdx) || !ControlEffectAllowed(g_cfg.bar.effectIdx);
}
static uint64_t ControlGeneration(void) {
    uint64_t h=ScHash(1,&g_cfg,sizeof(g_cfg));
    h=ScHash(h,&g_brightness.level,sizeof(g_brightness.level));
    return ScHash(h,&g_wantOff,sizeof(g_wantOff));
}
static void ControlRead(ScSnapshot *s) {
    s->generation=ControlGeneration(); s->value=g_brightness.level; s->value2=EFFECT_COUNT;
    s->flags=(!g_wantOff ? SC_ON : 0) | (ControlInputsNativeOnly() ? SC_PAUSED : 0) |
        ((g_brightnessWritePending || g_panelSaveFailed || g_applyPending || g_brightnessCfgSaveAt) ? SC_PENDING : 0);
    snprintf(s->title,sizeof(s->title),"Prism Lighting");
    snprintf(s->summary,sizeof(s->summary),
        "Engine process: %s. Master %d/1000 (exact). %s%s%s Input-reactive or sensor-enabled setups are native-only; Hub will not activate inputs.",
        IsEngineAlive() ? "running" : "not running",g_brightness.level,
        g_wantOff ? "Lighting is off. " : "",
        g_cfg.link ? "Keyboard and Bar are linked. " : "",
        (s->flags&SC_PENDING) ? "Save/publish pending; hardware not acknowledged. " : "Preferences published; hardware not acknowledged. ");
    for (int i=0;i<2;i++) {
        const GroupCfg *group=i ? &g_cfg.bar : &g_cfg.kbd;
        ScRow *r=&s->rows[s->count++]; r->id=i; r->kind=SC_LIGHT;
        r->value=group->brightness; r->extra=group->speed;
        r->choice=100+group->effectIdx; r->flags=group->on ? SC_ON : 0;
        snprintf(r->label,sizeof(r->label),"%s",i ? "Light Bar" : "Keyboard");
        snprintf(r->detail,sizeof(r->detail),"%s | %d%% | %s | speed %.1fx",group->on ? "On" : "Off",
            group->brightness,kEffects[group->effectIdx].label,group->speed/10.0);
    }
    for (int i=0;i<EFFECT_COUNT && s->count<SC_ROWS;i++) if (ControlEffectAllowed(i)) {
        ScRow *r=&s->rows[s->count++]; r->id=100+i; r->kind=SC_EFFECT_ROW;
        snprintf(r->label,sizeof(r->label),"%s",kEffects[i].label);
        snprintf(r->detail,sizeof(r->detail),"%s",kEffects[i].hint);
    }
    s->total=s->count;
}
static uint32_t ControlRun(const ScRequest *q) {
    /* Reconcile outside edits before applying: never overwrite a newer native
       change, nor treat a failed pending publish as permission for stale disk. */
    SyncMasterBrightness(); SyncExternalPanelCfg();
    if (ControlGeneration()!=q->generation || g_dragKind!=HIT_NONE || !IsWindowEnabled(g_hwnd)) return SC_STALE;
    if (ControlInputsNativeOnly()) return SC_DENIED;
    if (q->op==SC_PRIMARY) {
        SetMasterBrightnessLevel(q->value);
        return g_brightnessWritePending ? SC_FAILED : SC_OK;
    }
    if (q->row<0 || q->row>1) return SC_INVALID;
    GroupCfg *group=q->row ? &g_cfg.bar : &g_cfg.kbd;
    if (q->op==SC_VALUE) group->brightness=q->value;
    else if (q->op==SC_ENABLE) group->on=q->value!=0;
    else if (q->op==SC_SPEED) group->speed=q->value;
    else if (q->op==SC_EFFECT && ControlEffectAllowed(q->value-100)) group->effectIdx=q->value-100;
    else return SC_INVALID;
    int tab=g_tab; g_tab=q->row; SyncLinkedZone(); g_tab=tab;
    FlushLiveApply(); InvalidateRect(g_hwnd,NULL,FALSE);
    return g_panelSaveFailed ? SC_FAILED : SC_OK;
}
