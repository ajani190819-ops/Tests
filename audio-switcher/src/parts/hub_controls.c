/* Core Audio stays on the existing app's COM/UI thread. Exact ordered OS
   endpoint/session-instance identities, not display names/PIDs, bind rows. */
#define SC_SERVER
#include "../../../shared/win32/suite_control.h"
static ScServer g_controlServer;
static wchar_t g_controlAudioIds[SC_ROWS][1024];
static uint32_t g_controlAudioCount;
static int g_controlAudioEndpointCount;
static uint64_t AudioControlGeneration(void) {
    uint32_t count=(uint32_t)(g_endpoint_count+g_session_count); int changed=count!=g_controlAudioCount || g_endpoint_count!=g_controlAudioEndpointCount;
    for (uint32_t i=0;i<count && i<SC_ROWS;i++) {
        const wchar_t *id=i<(uint32_t)g_endpoint_count ? g_endpoints[i].id : g_sessions[i-g_endpoint_count].instance_id;
        if (wcscmp(g_controlAudioIds[i],id)) changed=1;
    }
    if (changed) {
        for (uint32_t i=0;i<count && i<SC_ROWS;i++) {
            const wchar_t *id=i<(uint32_t)g_endpoint_count ? g_endpoints[i].id : g_sessions[i-g_endpoint_count].instance_id;
            wcscpy(g_controlAudioIds[i],id);
        }
        g_controlAudioCount=count; g_controlAudioEndpointCount=g_endpoint_count;
        if (++g_audioControlEpoch==0) ++g_audioControlEpoch;
    }
    return g_audioControlEpoch;
}

static void ControlRead(ScSnapshot *s) {
    s->generation=AudioControlGeneration();
    snprintf(s->title,sizeof(s->title),"Audio Switcher");
    snprintf(s->summary,sizeof(s->summary),
        "%d outputs, %d app sessions. Windows/Core Audio state; switching changes Console, Multimedia and Communications defaults. Remembered app levels stay owned by Audio Switcher.",
        g_endpoint_count,g_session_count);
    s->total=(uint32_t)(g_endpoint_count+g_session_count);
    for (int i=0;i<g_endpoint_count && s->count<SC_ROWS;i++) {
        ScRow *r=&s->rows[s->count++]; r->id=i; r->kind=SC_ENDPOINT;
        r->flags=(g_endpoints[i].is_default ? SC_CHOSEN : 0) | (g_endpoints[i].id_exact ? 0 : SC_PAUSED); r->value=-1;
        ScText(r->label,sizeof(r->label),g_endpoints[i].name);
        float volume=0; BOOL mute=FALSE;
        if (g_endpoints[i].id_exact && g_endpoints[i].vol &&
            SUCCEEDED(CALL_VTBL1(g_endpoints[i].vol,GetMasterVolumeLevelScalar,&volume)) &&
            SUCCEEDED(CALL_VTBL1(g_endpoints[i].vol,GetMute,&mute))) {
            r->value=(int)lroundf(volume*1000.0f); if (!mute) r->flags|=SC_ON;
        }
        snprintf(r->detail,sizeof(r->detail),"Output%s | %s",(r->flags&SC_CHOSEN) ? " (default)" : "",
            r->value<0 ? "volume unavailable" : (r->flags&SC_ON) ? "unmuted" : "muted");
    }
    for (int i=0;i<g_session_count && s->count<SC_ROWS;i++) {
        ScRow *r=&s->rows[s->count++]; r->id=1000+i; r->kind=SC_SESSION; r->value=-1;
        ScText(r->label,sizeof(r->label),g_sessions[i].name);
        float volume=0; BOOL mute=FALSE;
        if (g_sessions[i].instance_id[0] && g_sessions[i].svol && SUCCEEDED(CALL_VTBL1(g_sessions[i].svol,GetMasterVolume,&volume)) &&
            SUCCEEDED(CALL_VTBL1(g_sessions[i].svol,GetMute,&mute))) {
            r->value=(int)lroundf(volume*1000.0f); if (!mute) r->flags|=SC_ON;
        }
        snprintf(r->detail,sizeof(r->detail),"App session | PID %lu%s | %s",(unsigned long)g_sessions[i].process_id,
            g_sessions[i].on_other_device ? " on another output" : "",
            r->value<0 ? "volume unavailable" : (r->flags&SC_ON) ? "unmuted" : "muted");
    }
}
static uint32_t ControlRun(const ScRequest *q) {
    if (q->op==SC_REFRESH) {
        HRESULT hr=endpoints_refresh(); sessions_refresh(); refresh_ui();
        return SUCCEEDED(hr) && SUCCEEDED(g_sessions_hr) ? SC_OK : SC_FAILED;
    }
    if (q->generation!=AudioControlGeneration()) return SC_STALE;
    BOOL ok=FALSE;
    if (q->row>=0 && q->row<g_endpoint_count) {
        if (!g_endpoints[q->row].id_exact) return SC_FAILED;
        if (q->op==SC_SELECT) {
            ok=SUCCEEDED(endpoint_make_default(q->row));
            /* A partial role-switch failure is still a possible state change. */
            endpoints_refresh(); sessions_refresh();
        } else if (q->op==SC_VALUE) ok=endpoint_set_volume(q->row,q->value/1000.0f);
        else if (q->op==SC_MUTE) ok=endpoint_set_mute(q->row,q->value!=0);
    } else if (q->row>=1000 && q->row<1000+g_session_count) {
        int i=q->row-1000; AudioSession *session=&g_sessions[i];
        float volume=0; BOOL mute=FALSE;
        if (!session->instance_id[0] || !session->svol || FAILED(CALL_VTBL1(session->svol,GetMasterVolume,&volume)) ||
            FAILED(CALL_VTBL1(session->svol,GetMute,&mute))) return SC_FAILED;
        if (q->op==SC_VALUE) { volume=q->value/1000.0f; ok=session_set_volume(i,volume); }
        else if (q->op==SC_MUTE) { mute=q->value!=0; ok=session_set_mute(i,mute); }
        if (ok) levels_remember(session->key,volume,mute);
    }
    refresh_ui(); return ok ? SC_OK : SC_FAILED;
}
