/* Snapshot accepted UI state only. Provider/cache workers and stale-ticket
   rejection remain in Weather Report. No new location permission or poller. */
#define SC_SERVER
#include "../../../shared/win32/suite_control.h"
static ScServer g_controlServer;
static uint64_t ControlGeneration(void) {
    uint64_t h=ScHash(1,&g_placeN,sizeof(g_placeN));
    h=ScHash(h,&g_placeSel,sizeof(g_placeSel));
    h=ScHash(h,&g_placeTicket,sizeof(g_placeTicket));
    return ScHash(h,g_places,sizeof(g_places));
}
static void ControlRead(ScSnapshot *s) {
    s->generation=ControlGeneration();
    const Place *place=CurrentPlace();
    if (place) ScText(s->title,sizeof(s->title),place->name);
    else snprintf(s->title,sizeof(s->title),"Weather Report - no selected place");
    double point=EnsWindowProb(&g_ens,g_fc.have ? g_fc.nowIdx : 0,6);
    double regional=g_fc.have ? PoPWindowMax(&g_fc,0,6) : NAN;
    s->value=isnan(point) ? -1 : (int)llround(point*1000.0);
    s->value2=isnan(regional) ? -1 : (int)llround(regional*10.0);
    wchar_t status[512],pointText[40],regionalText[40];
    if (s->value<0) wcscpy(pointText,L"unavailable");
    else _snwprintf(pointText,40,L"%d%%",(s->value+5)/10);
    if (s->value2<0) wcscpy(regionalText,L"unavailable");
    else _snwprintf(regionalText,40,L"%d%%",(s->value2+5)/10);
    _snwprintf(status,512,L"Exact-point rain, next 6 hours: %s. Regional/provider PoP (secondary): %s. Forecast fetched: %s. Open-Meteo ensemble/forecast; RainViewer radar; OpenStreetMap basemap. %s",
        pointText,regionalText,g_fc.have ? g_fc.fetched : L"not available",g_status);
    status[511]=0; ScText(s->summary,sizeof(s->summary),status);
    for (int i=0;i<g_placeN && s->count<SC_ROWS;i++) {
        ScRow *r=&s->rows[s->count++]; r->id=i; r->kind=SC_PLACE;
        r->flags=i==g_placeSel ? SC_CHOSEN : 0;
        ScText(r->label,sizeof(r->label),g_places[i].name);
        ScText(r->detail,sizeof(r->detail),g_places[i].region);
    }
    for (int i=0;g_fc.have && i<g_fc.dayN && i<FC_DAYS && s->count<SC_ROWS;i++) {
        ScRow *r=&s->rows[s->count++]; r->id=100+i; r->kind=SC_FORECAST;
        ScText(r->label,sizeof(r->label),g_fc.days[i].label);
        double chance=PlannerPointRainChance(&g_fc,&g_ens,&g_fc.days[i]);
        r->value=isnan(chance) ? -1 : (int)llround(chance*1000.0);
        char odds[32];
        if (r->value<0) snprintf(odds,sizeof(odds),"unavailable");
        else snprintf(odds,sizeof(odds),"%d%%",(r->value+5)/10);
        snprintf(r->detail,sizeof(r->detail),"Point rain %s | %.0f / %.0f F | regional PoP %.0f%% (secondary)",
            odds,g_fc.days[i].maxF,g_fc.days[i].minF,g_fc.days[i].regionalPoP);
    }
    s->total=s->count;
}
static uint32_t ControlRun(const ScRequest *q) {
    if (q->generation!=ControlGeneration()) return SC_STALE;
    if (q->op==SC_SELECT && q->row>=0 && q->row<g_placeN) {
        OnPickSavedRow(q->row); return SC_OK;
    }
    if (q->op==SC_REFRESH && CurrentPlace()) {
        StatusSet(L"Refreshing forecast and radar...",0);
        RequestPlaceData(CurrentPlace()); return SC_OK;
    }
    return SC_FAILED;
}
