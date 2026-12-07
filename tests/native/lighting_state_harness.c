/* Production panel persistence/master adapter, with an in-memory filesystem.
   No host profiles, owner data, Win32 input or lighting hardware are accessed. */
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <wchar.h>
#include <math.h>
#include <errno.h>
#include <limits.h>
typedef int BOOL;
typedef uint32_t DWORD, COLORREF;
typedef unsigned UINT;
typedef uint64_t ULONGLONG;
typedef void *HWND;
typedef struct { int left,top,right,bottom; } RECT;
enum { HIT_NONE=0,HIT_SLIDER_MASTER=4,HIT_WIDTH_0=20,HIT_SLIDER_SPEED=32,HIT_SLIDER_BRIGHT=33,HIT_SLIDER_UPDATE=100,
       HIT_WHITE_RED=110,HIT_WHITE_GREEN,HIT_WHITE_BLUE };
static int g_tab;
#define TRUE 1
#define FALSE 0
#define MAX_PATH 260
#define MOD_CONTROL 2
#define MOD_ALT 1
#define MOD_SHIFT 4
#define MOD_WIN 8
#define VK_SNAPSHOT 0x2c
#define RGB(r,g,b) ((COLORREF)((r) | ((g)<<8) | ((b)<<16)))
#define GetRValue(c) ((unsigned)((c)&255))
#define GetGValue(c) ((unsigned)(((c)>>8)&255))
#define GetBValue(c) ((unsigned)(((c)>>16)&255))
#define ZeroMemory(p,n) memset(p,0,n)
#define _stricmp strcasecmp
#define _snwprintf swprintf
#define _snprintf snprintf
static const char *scenario;
#define CHECK(c) do { if (!(c)) { fprintf(stderr,"%s C line %d: %s\n",scenario,__LINE__,#c); exit(1); } } while (0)
static int dpi=96, g_dragKind, g_dragIdx=-1, captureReleases;
static BOOL g_quitting;
static HWND capture;
static HWND GetCapture(void) { return capture; }
static void ReleaseCapture(void) { CHECK(g_dragKind==HIT_NONE);capture=NULL;captureReleases++; }
typedef void *HDC, *HFONT;
enum {COL_MUTED=1,COL_ACCENT,COL_BORDER,COL_ACCENT_STRONG,DT_LEFT=1,DT_VCENTER=2,DT_SINGLELINE=4,DT_NOPREFIX=8,DT_RIGHT=16};
static RECT painted[4];static int paintCount;
static void *SelectObject(HDC dc,HFONT font) { (void)dc;return font; }
static void SetTextColor(HDC dc,COLORREF color) { (void)dc;(void)color; }
static void DrawTextW(HDC dc,const wchar_t *text,int len,RECT *r,int flags) { (void)dc;(void)text;(void)len;(void)r;(void)flags; }
static int S(int value,int scale) { return (value*scale+48)/96; }
static int GetWinDpi(HWND hwnd) { (void)hwnd;return dpi; }
static void SmoothRoundRect(uint32_t *px,int w,int h,const RECT *r,float radius,COLORREF color,COLORREF border,int top,int bottom) {
    (void)px;(void)w;(void)h;(void)radius;(void)color;(void)border;(void)top;(void)bottom;
    CHECK(paintCount<4);painted[paintCount++]=*r;
}
#include "lighting_group_cfg_subject.h"
#include "alive_settings.h"
typedef struct {
    SensorCfg inputs;
    int masterBrightness; BOOL overlay, link, smooth; int updateHz; char onExit[16];
    COLORREF customColors[16]; GroupCfg kbd, bar;
} PanelCfg;
static const struct { const char *label, *token; } kEffects[] = {
    {"Scrolling gradient", "gradient"}, {"Rainbow", "rainbow"}, {"Solid", "static"}
};
#define EFFECT_COUNT 3
static PanelCfg g_cfg;
static HWND g_hwnd;
static wchar_t g_toastText[96], g_statusText[256];
static ULONGLONG tick=1000, g_toastAt, g_lastFnPoll, g_applyAtTick;
static BOOL g_applyPending, g_wantOff;
static const wchar_t *g_panelPath=L"panel", *g_livePath=L"live", *g_themePath=L"theme";
static char panel[32768], live[64], theme[8192];
static BOOL panelExists, liveExists, writeOk=TRUE;
static int panelWrites, liveWrites, themeWrites, osdShows;
static char *ReadFileUtf8(const wchar_t *p,DWORD *len) {
    const char *s=p==g_panelPath?panel:p==g_livePath?live:theme;
    if ((p==g_panelPath&&!panelExists)||(p==g_livePath&&!liveExists)) return NULL;
    if(len) *len=(DWORD)strlen(s);
    char *r=malloc(strlen(s)+1); CHECK(r); strcpy(r,s); return r;
}
static BOOL WriteAtomicUtf8(const wchar_t *p,const char *s) {
    if(p==g_panelPath) panelWrites++;
    else if(p==g_livePath) liveWrites++;
    else if(p==g_themePath) themeWrites++;
    else CHECK(FALSE);
    if(!writeOk) return FALSE;
    if(p==g_panelPath) { CHECK(strlen(s)<sizeof(panel)); strcpy(panel,s); panelExists=TRUE; }
    if(p==g_livePath) { CHECK(strlen(s)<sizeof(live)); strcpy(live,s); liveExists=TRUE; }
    if(p==g_themePath) { CHECK(strlen(s)<sizeof(theme)); strcpy(theme,s); }
    return TRUE;
}
static BOOL FileExistsW(const wchar_t *p) { return p==g_panelPath?panelExists:liveExists; }
static ULONGLONG GetTickCount64(void) { return tick; }
static void PresetPath(wchar_t *p) { p[0]=0; }
static UINT GetPrivateProfileIntW(const wchar_t *s,const wchar_t *k,UINT d,const wchar_t *p) {
    (void)s;(void)k;(void)p;return d;
}
static BOOL RegisterHotKey(HWND h,int id,UINT mod,UINT key) { (void)h;(void)id;(void)mod;(void)key;return TRUE; }
static void InvalidateRect(HWND h,const void *r,BOOL e) { (void)h;(void)r;(void)e; }
static void OsdShow(int pct) { CHECK(pct>=0&&pct<=100); osdShows++; }
static BOOL IsEngineAlive(void) { return TRUE; }
static void StartEngine(void) { CHECK(FALSE); }
static GroupCfg *CurGroup(void) { return g_tab?&g_cfg.bar:&g_cfg.kbd; }
static void SyncLinkedZone(void);
static void SavePanelCfg(void);
static void ScheduleLiveApply(void);
static void WriteThemeJson(void);
#include "lighting_state_subject.h"
static void Fixture(int smooth,int kbd,int bar,int reverseOrder) {
    snprintf(panel,sizeof(panel),
        "{\"metadata\":{\"Smooth\":true,\"Equalise\":true,\"text\":\"} Kbd \\\" Bar\"},"
        "%s\"Bar\":{\"On\":false,\"Equalise\":%s,\"Brightness\":23,\"keepBar\":7},"
        "\"Kbd\":{\"On\":true,\"Equalise\":%s,\"Brightness\":77,\"Speed\":13,\"keepKbd\":[1,2]},"
        "\"Brightness\":50,\"Overlay\":false,\"Link\":false,\"OnExit\":\"white\","
        "\"Custom\":[16777215,123,16777215,456],%s\"keepRoot\":{\"a\":[false,1.5,null]}}",
        reverseOrder?"":"\"Smooth\":true,",bar?"true":"false",kbd?"true":"false",
        reverseOrder?(smooth?"\"Smooth\":true,":"\"Smooth\":false,"):"\"Smooth\":false,");
    panelExists=TRUE; liveExists=TRUE; strcpy(live,"500\r\n");
    panelWrites=liveWrites=themeWrites=osdShows=0; writeOk=TRUE;
    g_lastFnPoll=0;g_applyPending=FALSE;g_wantOff=FALSE;tick+=1000;
    LoadPanelCfg();
    g_brightnessChannelReady=TRUE; /* fixture represents an already-running engine */
}
static void TestRestoration(void) {
    for(int sm=0;sm<2;sm++) for(int k=0;k<2;k++) for(int b=0;b<2;b++) {
        Fixture(sm,k,b,TRUE);
        CHECK(g_cfg.smooth==sm && g_cfg.kbd.equalise==k && g_cfg.bar.equalise==b);
        CHECK(g_cfg.masterBrightness==50 && g_cfg.kbd.brightness==77 && g_cfg.bar.brightness==23);
        CHECK(!g_cfg.overlay && !g_cfg.link && !strcmp(g_cfg.onExit,"white"));
        g_cfg.kbd.speed=19; SavePanelCfg();
        CHECK(panelWrites==1);
        LoadPanelCfg(); WriteThemeJson();
        CHECK(g_cfg.smooth==sm && g_cfg.kbd.equalise==k && g_cfg.bar.equalise==b);
        CHECK(g_cfg.kbd.speed==19 && g_cfg.kbd.on && !g_cfg.bar.on);
        char want[32]; snprintf(want,sizeof(want),"\"Smooth\": %s",sm?"true":"false");
        CHECK(strstr(theme,want));
    }
}
static void TestScopeAndLegacy(void) {
    strcpy(panel,"{\"Kbd\":{\"metadata\":{\"Equalise\":true},\"Equalise\":false},\"Bar\":{\"Equalise\":true},\"Smooth\":false}");
    panelExists=TRUE;LoadPanelCfg();
    CHECK(!g_cfg.kbd.equalise && g_cfg.bar.equalise && !g_cfg.smooth);
    strcpy(panel,"{\"Smooth\":false,\"Equalise\":false,\"Mirror\":true,\"Effect\":\"Rainbow\",\"Brightness\":42}");
    LoadPanelCfg();CHECK(!g_cfg.smooth && !g_cfg.kbd.equalise && g_cfg.kbd.mirror);
    CHECK(g_cfg.bar.equalise && g_cfg.masterBrightness==42 && g_cfg.kbd.brightness==100);
    SavePanelCfg();LoadPanelCfg();CHECK(!g_cfg.kbd.equalise && g_cfg.bar.equalise);
}
static void TestExternalMerge(void) {
    Fixture(TRUE,TRUE,FALSE,TRUE);
    /* Hub changes both preferences after the native panel loaded them. */
    strcpy(panel,"{\"Smooth\":false,\"Brightness\":50,\"Kbd\":{\"Equalise\":false,\"Speed\":13},\"Bar\":{\"Equalise\":true,\"Brightness\":23},\"external\":99}");
    g_cfg.kbd.speed=24;SavePanelCfg();LoadPanelCfg();
    CHECK(!g_cfg.smooth && !g_cfg.kbd.equalise && g_cfg.bar.equalise);
    CHECK(g_cfg.kbd.speed==24 && g_cfg.bar.brightness==23);
    CHECK(strstr(panel,"\"external\":99"));
}
static void TestUnknownAndCustom(void) {
    Fixture(FALSE,FALSE,TRUE,TRUE);
    CHECK(g_cfg.customColors[0]==16777215 && g_cfg.customColors[1]==123 &&
          g_cfg.customColors[2]==16777215 && g_cfg.customColors[3]==456);
    g_cfg.kbd.speed++;SavePanelCfg();
    CHECK(strstr(panel,"\"keepRoot\":{\"a\":[false,1.5,null]}"));
    CHECK(strstr(panel,"\"keepKbd\":[1,2]") && strstr(panel,"\"keepBar\":7"));
    LoadPanelCfg();CHECK(g_cfg.customColors[1]==123 && g_cfg.customColors[3]==456);
}
static void TestHotkeyRoundTrip(void) {
    for(int dir=-1;dir<=1;dir+=2) {
        Fixture(TRUE,TRUE,FALSE,TRUE);
        StepMasterBrightness(dir);
        tick+=45;PollFnBrightness();FlushLiveApply();
        CHECK(atoi(live)==500+dir*100);
        CHECK(g_cfg.masterBrightness==50+dir*10);
        FlushPendingBrightnessCfg();LoadPanelCfg();
        CHECK(g_cfg.masterBrightness==50+dir*10);
    }
}
static void TestMalformedRefusal(void) {
    Fixture(FALSE,FALSE,TRUE,TRUE);
    strcpy(panel,"{\"Smooth\":false,\"Kbd\":");
    char before[128];strcpy(before,panel);g_cfg.kbd.speed=29;SavePanelCfg();
    CHECK(!strcmp(panel,before));
    CHECK(!g_cfg.smooth && !g_cfg.kbd.equalise && g_cfg.kbd.speed==29);
}
static void TestExactAndSlider(void) {
    Fixture(FALSE,FALSE,TRUE,TRUE);
    SetMasterBrightnessLevel(565);SavePanelCfg();LoadPanelCfg();
    CHECK(g_brightness.level==565&&g_cfg.masterBrightness==57);
    WriteLiveBrightness();CHECK(atoi(live)==565);
    RECT track={-9,0,109,10};
    BrightnessPress(&g_brightness,1,1,tick);
    ApplySliderDrag(HIT_SLIDER_MASTER,0,track,25);
    CHECK(g_brightness.level==250&&atoi(live)==250&&!g_brightness.active);
    ApplySliderDrag(HIT_SLIDER_BRIGHT,0,track,63);FlushLiveApply();
    CHECK(g_cfg.kbd.brightness==63&&g_cfg.bar.brightness==23);
    CHECK(g_brightness.level==250&&atoi(live)==250&&!g_cfg.kbd.equalise&&g_cfg.bar.equalise&&!g_cfg.smooth);
    strcpy(live,"565");tick+=45;PollFnBrightness();
    int writes=liveWrites;g_cfg.kbd.speed++;FlushLiveApply();
    CHECK(atoi(live)==565&&g_brightness.level==565&&liveWrites==writes);
    SavePanelCfg();LoadPanelCfg();CHECK(g_brightness.level==565);
    /* A legacy percent-only write invalidates an obsolete exact projection. */
    strcpy(panel,"{\"Brightness\":42,\"MasterLevel\":565}");LoadPanelCfg();
    CHECK(g_brightness.level==420);
}
static void TestStaleStartup(void) {
    Fixture(FALSE,FALSE,TRUE,TRUE);
    strcpy(panel,"{\"Brightness\":42,\"Smooth\":false,\"Kbd\":{\"Equalise\":false}}");
    strcpy(live,"990");LoadPanelCfg();SyncMasterBrightness();
    CHECK(g_brightness.level==420&&!g_cfg.smooth&&!g_cfg.kbd.equalise);
    WriteLiveBrightness();CHECK(atoi(live)==420&&g_brightnessChannelReady);
    strcpy(live,"565");tick+=35;PollFnBrightness();CHECK(g_brightness.level==565);
    FlushPendingBrightnessCfg(); /* normal restart/quit flush */
    SavePanelCfg();LoadPanelCfg();WriteLiveBrightness();
    CHECK(g_brightness.level==565&&atoi(live)==565);
}
static void TestFailedSaveRetry(void) {
    Fixture(FALSE,FALSE,TRUE,TRUE);
    SetMasterBrightnessLevel(565);g_cfg.kbd.speed=24;
    char before[32768];strcpy(before,panel);
    writeOk=FALSE;SavePanelCfg();CHECK(g_panelSaveFailed&&!strcmp(before,panel));
    writeOk=TRUE;tick+=400;FlushPendingBrightnessCfg();
    CHECK(!g_panelSaveFailed);LoadPanelCfg();
    CHECK(g_brightness.level==565&&g_cfg.kbd.speed==24&&!g_cfg.smooth&&!g_cfg.kbd.equalise&&g_cfg.bar.equalise);
}
static void TestUpdateRate(void) {
    panelExists=FALSE;LoadPanelCfg();CHECK(g_cfg.updateHz==60);
    Fixture(FALSE,FALSE,TRUE,TRUE);
    CHECK(g_cfg.updateHz==60);
    SetMasterBrightnessLevel(565);SavePanelCfg();
    GroupCfg kb=g_cfg.kbd,bar=g_cfg.bar;
    RECT track={-9,0,244,10};
    const int rates[]={5,60,144,240,37};
    for(unsigned i=0;i<sizeof(rates)/sizeof(rates[0]);i++) {
        g_cfg.link=TRUE;g_tab=(int)(i%2);
        int writes=liveWrites;
        ApplySliderDrag(HIT_SLIDER_UPDATE,0,track,rates[i]-5);FlushLiveApply();
        CHECK(g_cfg.updateHz==rates[i]);
        CHECK(!memcmp(&kb,&g_cfg.kbd,sizeof(kb))&&!memcmp(&bar,&g_cfg.bar,sizeof(bar)));
        CHECK(g_brightness.level==565&&atoi(live)==565&&liveWrites==writes);
        CHECK(!g_cfg.smooth&&!g_cfg.kbd.equalise&&g_cfg.bar.equalise);
        char want[40];snprintf(want,sizeof(want),"\"UpdateHz\": %d",rates[i]);
        CHECK(strstr(theme,want));LoadPanelCfg();CHECK(g_cfg.updateHz==rates[i]);
    }
    /* Only the root-direct integer is a setting, with safe legacy fallback. */
    const char *bad[]={"null","4","241","144.5","true","\"144\""};
    for(unsigned i=0;i<sizeof(bad)/sizeof(bad[0]);i++) {
        snprintf(panel,sizeof(panel),"{\"UpdateHz\":%s,\"Kbd\":{\"UpdateHz\":144}}",bad[i]);
        LoadPanelCfg();CHECK(g_cfg.updateHz==60);
    }
    strcpy(panel,"{\"metadata\":{\"UpdateHz\":144}}");LoadPanelCfg();CHECK(g_cfg.updateHz==60);
    Fixture(FALSE,FALSE,TRUE,TRUE);
    strcpy(panel,"{\"UpdateHz\":144,\"external\":99}");g_cfg.kbd.speed=24;
    SavePanelCfg();LoadPanelCfg();CHECK(g_cfg.updateHz==144&&g_cfg.kbd.speed==24&&strstr(panel,"\"external\":99"));
    /* An intentional local rate edit wins, unrelated disk edits survive. */
    strcpy(panel,"{\"UpdateHz\":90,\"Smooth\":true,\"external\":99}");g_cfg.updateHz=240;
    SavePanelCfg();LoadPanelCfg();CHECK(g_cfg.updateHz==240&&g_cfg.smooth);
    g_tab=0;
}
static void TestSensorRoundtrip(void) {
    Fixture(FALSE,FALSE,TRUE,TRUE);
    CHECK(g_cfg.inputs.computer&&!g_cfg.inputs.playback&&!g_cfg.inputs.microphone&&!g_cfg.inputs.camera&&!g_cfg.inputs.automatic);
    SetMasterBrightnessLevel(565);SavePanelCfg();
    g_cfg.inputs.camera=TRUE;g_cfg.inputs.microphone=TRUE;g_cfg.inputs.automatic=TRUE;
    g_cfg.inputs.floor=20;g_cfg.inputs.ceiling=80;g_cfg.inputs.dark=150;g_cfg.inputs.bright=750;
    CHECK(g_cfg.inputs.clock&&g_cfg.inputs.nightStart==23&&g_cfg.inputs.nightEnd==7&&g_cfg.inputs.barFront==500);
    g_cfg.inputs.clock=FALSE;g_cfg.inputs.nightStart=1;g_cfg.inputs.nightEnd=9;g_cfg.inputs.barFront=125;
    int writes=liveWrites;SavePanelCfg();LoadPanelCfg();WriteThemeJson();
    CHECK(g_cfg.inputs.camera&&g_cfg.inputs.microphone&&g_cfg.inputs.automatic);
    CHECK(!g_cfg.inputs.clock&&g_cfg.inputs.nightStart==1&&g_cfg.inputs.nightEnd==9&&g_cfg.inputs.barFront==125);
    CHECK(strstr(theme,"\"Clock\":false")&&strstr(theme,"\"NightStart\":1")&&strstr(theme,"\"NightEnd\":9")&&strstr(theme,"\"BarFront\":125"));
    CHECK(g_cfg.inputs.floor==20&&g_cfg.inputs.ceiling==80&&g_cfg.inputs.dark==150&&g_cfg.inputs.bright==750);
    CHECK(g_brightness.level==565&&liveWrites==writes&&!g_cfg.smooth&&!g_cfg.kbd.equalise&&g_cfg.bar.equalise);
    CHECK(strstr(theme,"\"Camera\":true")&&strstr(theme,"\"Microphone\":true")&&strstr(theme,"\"AutoBrightness\":true"));
    /* An unrelated local edit must adopt external input toggles field-by-field. */
    char *tmp=malloc(strlen(panel)+1);CHECK(tmp);strcpy(tmp,panel);
    CHECK(PatchJsonMember(&tmp,"Inputs","Camera","false"));
    CHECK(PatchJsonMember(&tmp,"Inputs","Playback","true"));
    CHECK(PatchJsonMember(&tmp,"Inputs","Clock","true"));
    CHECK(PatchJsonMember(&tmp,"Inputs","NightStart","22"));
    CHECK(PatchJsonMember(&tmp,"Inputs","NightEnd","6"));
    CHECK(PatchJsonMember(&tmp,"Inputs","BarFront","750"));
    CHECK(PatchJsonMember(&tmp,"Inputs","keep","[1,2]"));
    strcpy(panel,tmp);free(tmp);g_cfg.inputs.computer=FALSE;g_cfg.inputs.barFront=375;g_cfg.kbd.speed=24;
    SavePanelCfg();LoadPanelCfg();
    CHECK(!g_cfg.inputs.camera&&g_cfg.inputs.microphone&&g_cfg.inputs.playback&&!g_cfg.inputs.computer);
    CHECK(g_cfg.inputs.clock&&g_cfg.inputs.nightStart==22&&g_cfg.inputs.nightEnd==6&&g_cfg.inputs.barFront==375);
    CHECK(JsonVal(JsonVal(panel,panel+strlen(panel),"Inputs"),panel+strlen(panel),"keep")&&g_cfg.kbd.speed==24&&g_brightness.level==565);
    tmp=malloc(strlen(panel)+1);CHECK(tmp);strcpy(tmp,panel);
    CHECK(PatchJsonMember(&tmp,"Inputs","BarFront","875"));
    CHECK(PatchJsonMember(&tmp,"Inputs","NightStart","0"));CHECK(PatchJsonMember(&tmp,"Inputs","NightEnd","8"));
    CHECK(PatchJsonMember(&tmp,"Inputs","Clock","false"));strcpy(panel,tmp);free(tmp);
    g_cfg.inputs.nightStart=2;g_cfg.inputs.microphone=FALSE;SavePanelCfg();LoadPanelCfg();
    CHECK(!g_cfg.inputs.microphone&&!g_cfg.inputs.clock&&g_cfg.inputs.barFront==875&&g_cfg.inputs.nightStart==2&&g_cfg.inputs.nightEnd==8);
}
static void TestSensorConsent(void) {
    panelExists=TRUE;
    strcpy(panel,"{\"Inputs\":{\"Clock\":\"true\",\"NightStart\":24,\"NightEnd\":-1,\"BarFront\":1000}}");
    LoadPanelCfg();CHECK(g_cfg.inputs.clock&&g_cfg.inputs.nightStart==23&&g_cfg.inputs.nightEnd==7&&g_cfg.inputs.barFront==500);
    strcpy(panel,"{\"Inputs\":{\"Clock\":false,\"NightStart\":0,\"NightEnd\":23,\"BarFront\":999}}");
    LoadPanelCfg();CHECK(!g_cfg.inputs.clock&&g_cfg.inputs.nightStart==0&&g_cfg.inputs.nightEnd==23&&g_cfg.inputs.barFront==999);
    strcpy(panel,"{\"Inputs\":{\"Camera\":\"true\",\"Microphone\":1,\"AutoBrightness\":null,\"Floor\":500,\"Ceiling\":-1,\"Dark\":-5,\"Bright\":2000}}");
    LoadPanelCfg();CHECK(!g_cfg.inputs.camera&&!g_cfg.inputs.microphone&&!g_cfg.inputs.automatic);
    CHECK(g_cfg.inputs.floor==30&&g_cfg.inputs.ceiling==100&&g_cfg.inputs.dark==100&&g_cfg.inputs.bright==800);
    strcpy(panel,"{\"metadata\":{\"Camera\":true},\"Inputs\":{\"Camera\":true,\"Microphone\":true}}");
    LoadPanelCfg();CHECK(g_cfg.inputs.camera&&g_cfg.inputs.microphone);
    strcpy(panel,"{\"metadata\":{\"Inputs\":{\"Camera\":true}}}");
    LoadPanelCfg();CHECK(!g_cfg.inputs.camera&&!g_cfg.inputs.microphone);
    strcpy(panel,"{\"Inputs\":{\"Floor\":90,\"Ceiling\":20,\"Dark\":600,\"Bright\":500}}");
    LoadPanelCfg();CHECK(g_cfg.inputs.floor==20&&g_cfg.inputs.ceiling==20);
    CHECK(g_cfg.inputs.dark==600&&g_cfg.inputs.bright==500); /* unknown, not fabricated lux */
}
static void TestSliderGeometry(void) {
    Fixture(FALSE,FALSE,TRUE,TRUE);g_cfg.link=FALSE;
    const int scales[]={96,120,144,168,192},widths[]={211,480,793};
    for(unsigned d=0;d<5;d++) for(unsigned w=0;w<3;w++) for(int value=0;value<=100;value++) {
        dpi=scales[d];RECT box={-23,50,widths[w]-23,80};int centers[2];
        for(int hot=0;hot<2;hot++) {
            paintCount=0;DrawSmoothSlider(NULL,NULL,1000,100,NULL,NULL,box,L"test",L"value",value/100.0,hot,dpi,0,100);
            CHECK(paintCount==3);centers[hot]=(painted[2].left+painted[2].right)/2;
            int inset=(9*dpi+48)/96,travel=widths[w]-2*inset;
            double expected=box.left+inset+value*travel/100.0;
            /* Either nearest pixel is valid at an exact half-pixel tie. */
            CHECK(fabs(centers[hot]-expected)<=0.500000001 && painted[2].left>=box.left && painted[2].right<=box.right);
            g_cfg.kbd.brightness=value;
            ApplySliderDrag(HIT_SLIDER_BRIGHT,0,box,centers[hot]);
            CHECK(g_cfg.kbd.brightness==value && g_cfg.bar.brightness==23 && !g_cfg.smooth);
            g_cfg.kbd.speed=1;ApplySliderDrag(HIT_SLIDER_SPEED,0,box,box.left-500);CHECK(g_cfg.kbd.speed==1);
            ApplySliderDrag(HIT_SLIDER_SPEED,0,box,box.right+500);CHECK(g_cfg.kbd.speed==50);
        }
        CHECK(centers[0]==centers[1]);
    }
    dpi=96;int before=g_cfg.kbd.brightness;
    ApplySliderDrag(HIT_SLIDER_BRIGHT,0,(RECT){0,0,18,20},900);CHECK(g_cfg.kbd.brightness==before);
}
static void TestCaptureLoss(void) {
    Fixture(FALSE,FALSE,TRUE,TRUE);HWND mine=(HWND)(uintptr_t)1,other=(HWND)(uintptr_t)2;
    for(int release=0;release<2;release++) for(int ours=0;ours<2;ours++) {
        g_dragKind=HIT_SLIDER_BRIGHT;g_dragIdx=3;capture=ours?mine:other;
        captureReleases=0;int before=panelWrites;
        CHECK(EndSliderDrag(mine,release));
        CHECK(g_dragKind==HIT_NONE && g_dragIdx==-1 && panelWrites==before+1);
        CHECK(captureReleases==(release&&ours));
        CHECK(capture==(release&&ours?NULL:ours?mine:other));
        CHECK(!EndSliderDrag(mine,release) && panelWrites==before+1);
    }
    g_quitting=TRUE;g_dragKind=HIT_SLIDER_MASTER;int before=panelWrites;
    CHECK(EndSliderDrag(mine,FALSE) && panelWrites==before && g_dragKind==HIT_NONE);
    g_quitting=FALSE;
}
static void TestPreferenceRetry(void) {
    for(int sm=0;sm<2;sm++) for(int k=0;k<2;k++) for(int b=0;b<2;b++) {
        Fixture(sm,k,b,TRUE);
        CHECK(g_brightnessCfgSaveAt==0);
        g_cfg.smooth=!sm;g_cfg.kbd.equalise=!k;g_cfg.bar.equalise=!b;
        writeOk=FALSE;FlushLiveApply();
        CHECK(g_panelSaveFailed && g_brightnessCfgSaveAt>tick && panelWrites==1);
        CHECK(!strcmp(live,"500\r\n") && liveWrites==0);
        tick+=999;PollFnBrightness();CHECK(panelWrites==1);
        tick+=40;PollFnBrightness();CHECK(panelWrites==2 && g_panelSaveFailed);
        writeOk=TRUE;tick+=1001;PollFnBrightness();
        CHECK(panelWrites==3 && !g_panelSaveFailed && g_brightnessCfgSaveAt==0);
        tick+=2000;PollFnBrightness();CHECK(panelWrites==3 && liveWrites==0);
        LoadPanelCfg();CHECK(g_cfg.smooth==!sm && g_cfg.kbd.equalise==!k && g_cfg.bar.equalise==!b);
        CHECK(g_brightness.level==500 && strstr(panel,"\"keepRoot\":{\"a\":[false,1.5,null]}"));
    }
    /* A malformed external file is retained while a local preference waits.
       Once the exact original file is restored, retry preserves the edit. */
    Fixture(FALSE,FALSE,TRUE,TRUE);char original[32768];strcpy(original,panel);
    g_cfg.smooth=TRUE;strcpy(panel,"{broken");FlushLiveApply();
    CHECK(g_panelSaveFailed && !strcmp(panel,"{broken"));
    tick+=1100;PollFnBrightness();CHECK(!strcmp(panel,"{broken"));
    strcpy(panel,original);tick+=1100;PollFnBrightness();
    CHECK(!g_panelSaveFailed);LoadPanelCfg();CHECK(g_cfg.smooth && !g_cfg.kbd.equalise && g_cfg.bar.equalise);
}
static void TestExternalFacePreference(void) {
    for(int old=0;old<2;old++) {
        Fixture(FALSE,FALSE,TRUE,TRUE);
        g_cfg.inputs.headTracking=old;g_cfg.inputs.camera=TRUE;SavePanelCfg();
        char *copy=malloc(strlen(panel)+1);CHECK(copy);strcpy(copy,panel);
        CHECK(PatchJsonMember(&copy,"Inputs","HeadTracking",old?"false":"true"));
        CHECK(PatchJsonMember(&copy,"Inputs","Camera","false"));
        strcpy(panel,copy);free(copy);g_cfg.kbd.speed=24;
        SavePanelCfg();LoadPanelCfg();WriteThemeJson();
        CHECK(g_cfg.inputs.headTracking==!old && !g_cfg.inputs.camera && !g_cfg.inputs.microphone);
        CHECK(g_cfg.kbd.speed==24 && !g_cfg.smooth && !g_cfg.kbd.equalise && g_cfg.bar.equalise);
        char wanted[40];snprintf(wanted,sizeof(wanted),"\"HeadTracking\":%s",old?"false":"true");CHECK(strstr(theme,wanted));
        /* An intentional unsaved local change still wins the three-way merge. */
        g_cfg.inputs.headTracking=old;SavePanelCfg();LoadPanelCfg();
        CHECK(g_cfg.inputs.headTracking==old && !g_cfg.inputs.camera && !g_cfg.inputs.microphone);
    }
}
static void TestOutputBalance(void) {
    panelExists=TRUE;strcpy(panel,"{}");LoadPanelCfg();
    for(int c=0;c<3;c++) CHECK(g_cfg.kbd.white[c]==100 && g_cfg.bar.white[c]==100);
    strcpy(panel,"{\"Brightness\":57,\"MasterLevel\":565,\"metadata\":{\"WhiteRed\":3},\"Kbd\":{\"WhiteRed\":100,\"WhiteGreen\":84,\"WhiteBlue\":57,\"keep\":9},\"Bar\":{\"WhiteRed\":92,\"WhiteGreen\":100,\"WhiteBlue\":75}}");
    LoadPanelCfg();CHECK(g_brightness.level==565&&g_cfg.kbd.white[1]==84&&g_cfg.kbd.white[2]==57&&g_cfg.bar.white[0]==92&&g_cfg.bar.white[2]==75);
    g_cfg.kbd.speed=24;SavePanelCfg();LoadPanelCfg();WriteThemeJson();
    CHECK(g_cfg.kbd.white[1]==84&&g_cfg.bar.white[2]==75&&g_cfg.kbd.speed==24&&g_brightness.level==565);
    const char *end=theme+strlen(theme),*keys=JsonVal(theme,end,"Kbd"),*bar=JsonVal(theme,end,"Bar");
    CHECK(JsonInt(keys,end,"WhiteGreen",-1)==84&&JsonInt(bar,end,"WhiteRed",-1)==92);
    CHECK(JsonInt(JsonVal(panel,panel+strlen(panel),"Kbd"),panel+strlen(panel),"keep",0)==9);
    for(int tab=0;tab<2;tab++) {
        g_tab=tab;g_cfg.link=TRUE;
        GroupCfg *src=CurGroup(),*dst=tab?&g_cfg.kbd:&g_cfg.bar;
        int saved[3];memcpy(saved,dst->white,sizeof(saved));
        src->swatches[0]=RGB(1,2,3);SyncLinkedZone();
        CHECK(!memcmp(saved,dst->white,sizeof(saved))&&dst->swatches[0]==src->swatches[0]);
        for(int channel=0;channel<3;channel++) {
            int old[3];memcpy(old,dst->white,sizeof(old));
            ApplySliderDrag(HIT_WHITE_RED+channel,0,(RECT){0,0,100,20},0);
            CHECK(src->white[channel]==0&&!memcmp(old,dst->white,sizeof(old)));
            ApplySliderDrag(HIT_WHITE_RED+channel,0,(RECT){0,0,100,20},110);
            CHECK(src->white[channel]==100&&g_brightness.level==565);
        }
    }
    /* Local R edit and an external B edit must both survive the merge. */
    strcpy(panel,"{\"Kbd\":{\"WhiteRed\":90,\"WhiteGreen\":80,\"WhiteBlue\":70}}");LoadPanelCfg();
    char *tmp=malloc(strlen(panel)+1);CHECK(tmp);strcpy(tmp,panel);
    CHECK(PatchJsonMember(&tmp,"Kbd","WhiteBlue","60"));strcpy(panel,tmp);free(tmp);
    g_cfg.kbd.white[0]=95;SavePanelCfg();LoadPanelCfg();
    CHECK(g_cfg.kbd.white[0]==95&&g_cfg.kbd.white[1]==80&&g_cfg.kbd.white[2]==60);
    strcpy(panel,"{\"Kbd\":{\"WhiteRed\":-1,\"WhiteGreen\":101,\"WhiteBlue\":\"50\"},\"Bar\":{\"WhiteRed\":0,\"WhiteGreen\":100,\"WhiteBlue\":1}}");
    LoadPanelCfg();CHECK(g_cfg.kbd.white[0]==100&&g_cfg.kbd.white[1]==100&&g_cfg.kbd.white[2]==100);
    CHECK(g_cfg.bar.white[0]==0&&g_cfg.bar.white[1]==100&&g_cfg.bar.white[2]==1);
}
int main(int argc,char **argv) {
    CHECK(argc==2);scenario=argv[1];
    if(!strcmp(scenario,"restore")) TestRestoration();
    else if(!strcmp(scenario,"scope-legacy")) TestScopeAndLegacy();
    else if(!strcmp(scenario,"external")) TestExternalMerge();
    else if(!strcmp(scenario,"unknown-custom")) TestUnknownAndCustom();
    else if(!strcmp(scenario,"hotkey")) TestHotkeyRoundTrip();
    else if(!strcmp(scenario,"malformed")) TestMalformedRefusal();
    else if(!strcmp(scenario,"exact-slider")) TestExactAndSlider();
    else if(!strcmp(scenario,"stale-startup")) TestStaleStartup();
    else if(!strcmp(scenario,"update-rate")) TestUpdateRate();
    else if(!strcmp(scenario,"failed-save")) TestFailedSaveRetry();
    else if(!strcmp(scenario,"sensor-roundtrip")) TestSensorRoundtrip();
    else if(!strcmp(scenario,"sensor-consent")) TestSensorConsent();
    else if(!strcmp(scenario,"output-balance")) TestOutputBalance();
    else if(!strcmp(scenario,"preference-retry")) TestPreferenceRetry();
    else if(!strcmp(scenario,"slider-geometry")) TestSliderGeometry();
    else if(!strcmp(scenario,"capture-loss")) TestCaptureLoss();
    else if(!strcmp(scenario,"external-face-preference")) TestExternalFacePreference();
    else CHECK(FALSE);
    printf("Lighting state %s passed\n",scenario);return 0;
}
