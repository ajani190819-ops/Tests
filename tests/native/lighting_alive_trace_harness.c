/* Actual native trace parser, preview reader and inspector, with synthetic
   files/time/config and recording drawing calls. Never starts an app/device. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <math.h>
typedef int BOOL;
typedef unsigned int DWORD;
typedef unsigned int COLORREF;
typedef int HDC;
typedef int HFONT;
typedef struct {int left,top,right,bottom;} RECT;
typedef struct {uint32_t dwLowDateTime,dwHighDateTime;} FILETIME;
typedef struct {FILETIME ftLastWriteTime;} WIN32_FILE_ATTRIBUTE_DATA;
typedef union {struct {uint32_t LowPart,HighPart;};uint64_t QuadPart;} ULARGE_INTEGER;
#define FALSE 0
#define TRUE 1
#define GetFileExInfoStandard 0
#define DT_LEFT 0
#define DT_VCENTER 1
#define DT_SINGLELINE 2
#define DT_END_ELLIPSIS 4
#define DT_NOPREFIX 8
#define COL_TEXT 1
#define COL_PILL_MUTED 2
#define COL_MUTED 3
#define COL_WARN 4
#define COL_ACCENT 5
#define COL_TELEMETRY 6
#define COL_GOOD 7
#define COL_IDLE_SLATE 8
#define COL_CARD 9
#define COL_BORDER 10
#define HIT_TAB_KBD 10
#define HIT_TAB_BAR 11
#define RGB(r,g,b) ((COLORREF)((r)|((g)<<8)|((b)<<16)))
#define GetRValue(c) ((c)&255)
#define GetGValue(c) (((c)>>8)&255)
#define GetBValue(c) (((c)>>16)&255)
static const char *scenario;
#define CHECK(c) do {if(!(c)){fprintf(stderr,"Alive trace %s line %d: %s\n",scenario,__LINE__,#c);exit(1);}} while(0)
#include "alive_trace.h"
typedef struct {int on,effectIdx,speed,reverse,mirror,loop,brightness,swatchCount;COLORREF swatches[2];} GroupCfg;
static struct {
    GroupCfg kbd,bar;
    int masterBrightness;
    struct {int computer,playback,microphone,camera,clock,nightStart,nightEnd,barFront,headTracking,cameraMirror;} inputs;
} g_cfg;
static const struct {const char *token;int usesPalette;} kEffects[]={{"alive",1},{"rainbow",0},{"gradient",1}};
static BOOL g_wantOff,engineAlive=TRUE,g_hasLiveFrame,g_aliveTraceLive;
static AliveTrace g_aliveTrace;
static int g_liveKbdN,g_liveBarN,g_hitCount,g_tab,g_hoverIdx=-1;
static int g_barLayoutN,g_barOrder[12];
static double g_barQ[12];
static COLORREF g_liveCols[64];
static uint64_t g_lastFrameTick,clockAt=1000000000ULL,fileAt=1000000000ULL;
static const wchar_t g_framePath[]=L"synthetic";
static const char *disk;
static int reads;
static int S(int n,int dpi) {return n*dpi/96;}
static GroupCfg *CurGroup(void) {return g_tab==0?&g_cfg.kbd:&g_cfg.bar;}
static BOOL IsEngineAlive(void) {return engineAlive;}
static uint64_t GetTickCount64(void) {return clockAt/10000;}
static void PollLayoutTxt(void) {}
static BOOL GetFileAttributesExW(const wchar_t *path,int kind,WIN32_FILE_ATTRIBUTE_DATA *attrs) {
    (void)path;(void)kind;attrs->ftLastWriteTime=(FILETIME){(uint32_t)fileAt,(uint32_t)(fileAt>>32)};
    return disk!=NULL;
}
static void GetSystemTimeAsFileTime(FILETIME *v) {*v=(FILETIME){(uint32_t)clockAt,(uint32_t)(clockAt>>32)};}
static char *ReadFileUtf8(const wchar_t *path,DWORD *size) {
    (void)path;reads++;*size=(DWORD)strlen(disk);
    char *s=malloc(*size+1);CHECK(s);memcpy(s,disk,*size+1);return s;
}
static COLORREF ParseHexColor(const char *text,COLORREF fallback) {
    unsigned n=0;if(sscanf(text,"#%6x",&n)!=1) return fallback;
    return RGB((n>>16)&255,(n>>8)&255,n&255);
}
static wchar_t labels[64][224];static int texts,bars,circles,hits[2];
static RECT drawingArea;
static void SelectObject(HDC dc,HFONT font) {(void)dc;(void)font;}
static void SetTextColor(HDC dc,COLORREF col) {(void)dc;(void)col;}
static void DrawTextW(HDC dc,const wchar_t *text,int n,RECT *r,int flags) {
    (void)dc;(void)n;(void)flags;
    CHECK(texts<64&&r->left>=drawingArea.left&&r->right<=drawingArea.right&&r->top>=drawingArea.top&&r->bottom<=drawingArea.bottom);
    wcsncpy(labels[texts++],text,223);
}
static void SmoothRoundRect(uint32_t *px,int W,int H,const RECT *r,float radius,COLORREF fill,COLORREF border,int top,int bottom) {
    (void)px;(void)W;(void)H;(void)radius;(void)fill;(void)border;(void)top;(void)bottom;
    CHECK(r->left>=drawingArea.left&&r->right<=drawingArea.right&&r->left<=r->right&&r->top>=drawingArea.top&&r->bottom<=drawingArea.bottom);bars++;
}

static float circleX[64],circleY[64],circleRadius[64];
static COLORREF circleFill[64],circleBorder[64];
static int tracks;
static void SmoothRingTrack(uint32_t *px,int W,int H,float cx,float cy,float radius,float width,COLORREF col,int top,int bottom) {
    (void)px;(void)W;(void)H;(void)cx;(void)cy;(void)radius;(void)width;(void)col;(void)top;(void)bottom;tracks++;
}
static void SmoothCircle(uint32_t *px,int W,int H,float x,float y,float radius,COLORREF fill,COLORREF border,int top,int bottom) {
    (void)px;(void)W;(void)H;(void)top;(void)bottom;
    CHECK(circles<64 && x-radius>=drawingArea.left && x+radius<=drawingArea.right &&
          y-radius>=drawingArea.top && y+radius<=drawingArea.bottom);
    circleX[circles]=x;circleY[circles]=y;circleRadius[circles]=radius;
    circleFill[circles]=fill;circleBorder[circles]=border;circles++;
}
static void AddHit(RECT r,int kind,int index) {(void)r;(void)index;CHECK(g_hitCount<2);hits[g_hitCount++]=kind;}
static void DrawSuiteBtn(HDC dc,uint32_t *px,int W,int H,HFONT f,RECT r,const wchar_t *s,int style,BOOL hot,int dpi,int top,int bottom) {
    (void)dc;(void)px;(void)W;(void)H;(void)f;(void)r;(void)s;(void)style;(void)hot;(void)dpi;(void)top;(void)bottom;
}
#include "lighting_alive_trace_subject.h"
static char frame[1024],trace[ALIVE_TRACE_LENGTH+1];static int words[ALIVE_TRACE_WORDS];
static void Encode(void) {
    memcpy(trace,"\nA4:",4);unsigned check=0;
    for(int i=0;i<ALIVE_TRACE_WORDS;i++) {
        snprintf(trace+4+i*4,5,"%04x",words[i]);check=(check*31u+(unsigned)words[i])&65535u;
    }
    snprintf(trace+4+ALIVE_TRACE_WORDS*4,5,"%04x",check);
    trace[ALIVE_TRACE_LENGTH-1]='\n';trace[ALIVE_TRACE_LENGTH]=0;
    snprintf(frame,sizeof(frame),"4;123456abcdef555555000000%s",trace);disk=frame;
}
static void Fixture(void) {
    memset(&g_cfg,0,sizeof(g_cfg));memset(words,0,sizeof(words));
    engineAlive=TRUE;g_wantOff=FALSE;g_hasLiveFrame=FALSE;g_aliveTraceLive=FALSE;g_tab=0;
    g_cfg.kbd.on=g_cfg.bar.on=1;g_cfg.kbd.brightness=g_cfg.bar.brightness=g_cfg.masterBrightness=100;
    g_cfg.kbd.speed=g_cfg.bar.speed=10;g_cfg.inputs.computer=1;
    clockAt=fileAt=1000000000ULL;reads=0;words[0]=1;words[1]=621;words[2]=541;words[3]=426;
    words[4]=g_cfg.inputs.clock=1;words[5]=g_cfg.inputs.nightStart=23;words[6]=g_cfg.inputs.nightEnd=7;words[7]=g_cfg.inputs.barFront=500;
    for(int z=0;z<2;z++) {
        int k=8+56*z;words[k++]=1;words[k++]=z==0?3:4;words[k++]=2;
        words[k++]=z==0?250:750;words[k++]=900;words[k++]=1100;words[k++]=400;words[k++]=500;
        for(int i=0;i<10;i++) words[k++]=i*100;
        for(int i=0;i<12;i++) words[k++]=i*160;
        for(int i=0;i<4;i++) words[k++]=300+i*100;
        for(int i=0;i<3;i++) words[k++]=800+i*100;
        int extension[]={780,631,400,123,600,1000,2,8,7,41,12,2400,121,3,2,400,500,600,700};
        memcpy(words+k,extension,sizeof(extension));
    }
    words[129]=1;words[134]=400;words[135]=631;
    Encode();
}
static int HasText(const wchar_t *s) {for(int i=0;i<texts;i++) if(wcsstr(labels[i],s)) return 1;return 0;}
static void Draw(int width,int dpi) {
    texts=bars=circles=g_hitCount=0;memset(labels,0,sizeof(labels));
    drawingArea=(RECT){S(16,dpi),S(12,dpi),S(width-16,dpi),S(12+306,dpi)};
    DrawAliveInspector(0,NULL,S(width,dpi),S(700,dpi),drawingArea,0,0,0,dpi,0,S(700,dpi));
    CHECK(g_hitCount==2&&hits[0]==HIT_TAB_KBD&&hits[1]==HIT_TAB_BAR);
}
static void Position(int width,int dpi) {
    texts=bars=circles=0;memset(labels,0,sizeof(labels));
    drawingArea=(RECT){S(16,dpi),S(12,dpi),S(width-16,dpi),S(12+66,dpi)};
    DrawAlivePosition(0,NULL,S(width,dpi),S(700,dpi),drawingArea,0,dpi,0,S(700,dpi));
}
int main(int argc,char **argv) {
    CHECK(argc==2);scenario=argv[1];Fixture();
    if(!strcmp(scenario,"parser")) {
        AliveTrace parsed;CHECK(ParseAliveTrace(trace,strlen(trace),&parsed));
        CHECK(parsed.mask==1&&parsed.live[0]==621&&parsed.live[1]==541&&parsed.live[2]==426);
        CHECK(parsed.group[0].mode==3&&parsed.group[1].mode==4&&parsed.group[0].candidate==2);
        CHECK(parsed.group[0].position==250&&parsed.group[1].position==750&&parsed.group[0].goal==900&&parsed.group[0].velocity==100);
        CHECK(parsed.group[0].input[9]==900&&parsed.group[0].hidden[0]==-1000&&parsed.group[0].hidden[11]==760);
        CHECK(parsed.group[0].score[3]==600&&parsed.group[1].action[2]==1000);
        CHECK(parsed.clock==1&&parsed.nightStart==23&&parsed.nightEnd==7&&parsed.barFront==500);
        CHECK(parsed.group[0].energy==780&&parsed.group[0].interest==631&&parsed.group[0].habituation==400&&parsed.group[0].novelty==123);
        CHECK(parsed.group[1].depth==600&&parsed.group[1].night==1000&&parsed.group[1].stage==2&&parsed.group[1].reason==8&&parsed.group[1].event==7);
        CHECK(parsed.group[1].commit==41&&parsed.group[1].targetAge==12&&parsed.group[1].sleepLeft==2400&&parsed.group[1].eventAge==121);
        CHECK(parsed.group[1].target==3&&parsed.group[1].behaviour==2&&parsed.group[1].drive[3]==700);
        char extra[ALIVE_TRACE_LENGTH+1];memcpy(extra,trace,ALIVE_TRACE_LENGTH);extra[ALIVE_TRACE_LENGTH]='\n';
        CHECK(!ParseAliveTrace(extra,sizeof(extra),&parsed));
        AliveTrace sentinel;memset(&sentinel,0x5a,sizeof(sentinel));
        for(size_t i=0;i<strlen(trace);i++) {parsed=sentinel;CHECK(!ParseAliveTrace(trace,i,&parsed)&&!memcmp(&parsed,&sentinel,sizeof(parsed)));}
        for(int i=0;i<ALIVE_TRACE_LENGTH-1;i++) {
            char saved=trace[i];trace[i]=saved=='f'?'e':'f';parsed=sentinel;
            CHECK(!ParseAliveTrace(trace,ALIVE_TRACE_LENGTH,&parsed)&&!memcmp(&parsed,&sentinel,sizeof(parsed)));trace[i]=saved;
        }
        CHECK(!ParseAliveTrace(NULL,ALIVE_TRACE_LENGTH,&parsed));
        int index[]={0,1,4,5,6,7,8,9,10,11,12,13,14,15,25,37,41,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59,60};
        int bad[]={16,1001,2,24,24,1000,16,5,5,1001,1001,2001,1001,1001,2001,2001,1001,1001,1001,1001,1001,1001,1001,5,14,14,6001,6001,6001,6001,8,5,1001};
        for(unsigned n=0;n<sizeof(index)/sizeof(index[0]);n++) {
            int before=words[index[n]];words[index[n]]=bad[n];Encode();
            CHECK(!ParseAliveTrace(trace,strlen(trace),&parsed));words[index[n]]=before;Encode();
        }
        words[9]=0;Encode();CHECK(!ParseAliveTrace(trace,strlen(trace),&parsed));
        words[8]=0;words[10]=words[59]=0;Encode();CHECK(ParseAliveTrace(trace,strlen(trace),&parsed));
    } else if(!strcmp(scenario,"shared-parser")) {
        AliveTrace parsed,sentinel;memset(&sentinel,0x39,sizeof(sentinel));
        CHECK(ParseAliveTrace(trace,strlen(trace),&parsed)&&parsed.owner==1&&parsed.boredom==400&&parsed.engagement==631);
        /* Range checks need otherwise valid, permitted audio; a consent rejection
           must not conceal a missing independent upper bound. Include endpoints. */
        words[0]=7;words[130]=words[131]=words[132]=words[134]=words[135]=1000;words[133]=2;Encode();
        CHECK(ParseAliveTrace(trace,strlen(trace),&parsed)&&parsed.soundLevel==1000&&parsed.rhythm==1000&&parsed.startle==1000&&parsed.listeningStyle==2);
        CHECK(parsed.boredom==1000&&parsed.engagement==1000);
        for(int k=129;k<136;k++) {
            int keep=words[k];words[k]=(k==129||k==133)?3:1001;Encode();parsed=sentinel;
            CHECK(!ParseAliveTrace(trace,strlen(trace),&parsed)&&!memcmp(&parsed,&sentinel,sizeof(parsed)));
            words[k]=keep;
        }
        words[0]=1;words[130]=words[131]=words[132]=words[133]=0;words[134]=400;words[135]=631;
        for(int k=130;k<=133;k++) {
            words[k]=1;Encode();parsed=sentinel;
            CHECK(!ParseAliveTrace(trace,strlen(trace),&parsed)&&!memcmp(&parsed,&sentinel,sizeof(parsed)));
            words[k]=0;
        }
        words[129]=0;Encode();CHECK(!ParseAliveTrace(trace,strlen(trace),&parsed));
        for(int z=0;z<2;z++) {words[8+56*z]=words[9+56*z]=words[10+56*z]=words[59+56*z]=0;}
        Encode();CHECK(!ParseAliveTrace(trace,strlen(trace),&parsed)); // orphaned metrics still fail
        words[134]=words[135]=0;Encode();CHECK(ParseAliveTrace(trace,strlen(trace),&parsed)&&parsed.owner==0);
        words[129]=2;words[0]=7;words[130]=750;words[131]=625;words[132]=900;words[133]=2;Encode();
        CHECK(ParseAliveTrace(trace,strlen(trace),&parsed)&&parsed.owner==2&&parsed.soundLevel==750&&parsed.rhythm==625&&parsed.startle==900&&parsed.listeningStyle==2);
    } else if(!strcmp(scenario,"head-parser")) {
        words[0]=9;words[120]=1;words[122]=3;words[123]=200;words[124]=400;words[125]=200;words[126]=300;words[127]=1;words[128]=250;
        Encode();AliveTrace parsed;CHECK(ParseAliveTrace(trace,strlen(trace),&parsed));
        CHECK(parsed.headTracking==1&&parsed.headState==3&&parsed.headX==200&&parsed.headAge==250);
        int indices[]={120,121,122,123,124,125,126,127,128};int bad[]={2,2,9,1001,1001,1001,1001,17,1001};
        AliveTrace sentinel;memset(&sentinel,0x5a,sizeof(sentinel));
        for(int i=0;i<9;i++) {int old=words[indices[i]];words[indices[i]]=bad[i];Encode();parsed=sentinel;CHECK(!ParseAliveTrace(trace,strlen(trace),&parsed)&&!memcmp(&parsed,&sentinel,sizeof(parsed)));words[indices[i]]=old;}
        for(int index=125;index<=127;index++) {int old=words[index];words[index]=0;Encode();CHECK(!ParseAliveTrace(trace,strlen(trace),&parsed));words[index]=old;}
        words[128]=751;Encode();CHECK(!ParseAliveTrace(trace,strlen(trace),&parsed));words[128]=250;
        words[123]=0;Encode();CHECK(!ParseAliveTrace(trace,strlen(trace),&parsed));words[123]=200;
        words[124]=0;Encode();CHECK(!ParseAliveTrace(trace,strlen(trace),&parsed));words[124]=400;
        words[123]=1000;Encode();CHECK(!ParseAliveTrace(trace,strlen(trace),&parsed));words[123]=200;
        words[124]=1000;Encode();CHECK(!ParseAliveTrace(trace,strlen(trace),&parsed));words[124]=400;
        words[120]=0;Encode();CHECK(!ParseAliveTrace(trace,strlen(trace),&parsed));words[120]=1;
        words[0]=1;Encode();CHECK(!ParseAliveTrace(trace,strlen(trace),&parsed));words[0]=9;
        words[122]=2;Encode();CHECK(!ParseAliveTrace(trace,strlen(trace),&parsed));
        words[123]=words[124]=words[125]=words[126]=0;words[58]=7;Encode();CHECK(ParseAliveTrace(trace,strlen(trace),&parsed));
        /* Range rejection must stand alone, not be hidden by the rectangle
           checks that also reject state 9 when tracked geometry is present. */
        words[122]=8;Encode();CHECK(ParseAliveTrace(trace,strlen(trace),&parsed));
        words[122]=9;Encode();parsed=sentinel;CHECK(!ParseAliveTrace(trace,strlen(trace),&parsed)&&!memcmp(&parsed,&sentinel,sizeof(parsed)));
        words[122]=2;
        words[120]=0;Encode();CHECK(!ParseAliveTrace(trace,strlen(trace),&parsed));words[120]=1;
        words[0]=1;Encode();CHECK(!ParseAliveTrace(trace,strlen(trace),&parsed));
    } else if(!strcmp(scenario,"head-freshness")) {
        words[0]=9;g_cfg.inputs.camera=g_cfg.inputs.headTracking=1;
        words[120]=1;words[122]=3;words[123]=200;words[124]=400;words[125]=200;words[126]=300;words[127]=1;words[128]=250;Encode();
        PollLivePreviewFrame();CHECK(g_aliveTraceLive&&g_aliveTrace.headState==3);
        g_cfg.inputs.headTracking=0;PollLivePreviewFrame();CHECK(!g_aliveTraceLive);g_cfg.inputs.headTracking=1;
        g_cfg.inputs.cameraMirror=1;PollLivePreviewFrame();CHECK(!g_aliveTraceLive);g_cfg.inputs.cameraMirror=0;
        fileAt=clockAt-5000000ULL;PollLivePreviewFrame();CHECK(g_aliveTraceLive&&g_aliveTrace.headState==3);
        words[128]=251;Encode();PollLivePreviewFrame();CHECK(g_aliveTraceLive&&g_aliveTrace.headState==8&&g_aliveTrace.headX==0&&g_aliveTrace.headW==0);
        fileAt=clockAt;words[128]=250;Encode();PollLivePreviewFrame();Draw(764,96);
        CHECK(HasText(L"Camera target: tracked")&&HasText(L"camera movement"));
        words[58]=7;Encode();PollLivePreviewFrame();Draw(764,96);CHECK(HasText(L"Tracking face position: x 20% (age 250ms), not identity or gaze."));
    } else if(!strcmp(scenario,"freshness")) {
        PollLivePreviewFrame();CHECK(g_aliveTraceLive&&g_hasLiveFrame&&reads==1&&g_aliveTrace.live[0]==621);
        CHECK(g_liveCols[0]==RGB(0x12,0x34,0x56)&&g_liveKbdN==4&&g_liveBarN==0);
        words[1]=999;Encode();PollLivePreviewFrame();CHECK(g_aliveTraceLive&&g_aliveTrace.live[0]==999);
        g_cfg.inputs.camera=1;PollLivePreviewFrame();CHECK(!g_aliveTraceLive);g_cfg.inputs.camera=0;
        int *fields[]={&g_cfg.inputs.clock,&g_cfg.inputs.nightStart,&g_cfg.inputs.nightEnd,&g_cfg.inputs.barFront};
        for(unsigned i=0;i<sizeof(fields)/sizeof(fields[0]);i++) {int old=*fields[i];*fields[i]=i==0?0:old+1;PollLivePreviewFrame();CHECK(!g_aliveTraceLive);*fields[i]=old;}
        fileAt=clockAt+1;PollLivePreviewFrame();CHECK(!g_aliveTraceLive&&!g_hasLiveFrame);
        fileAt=clockAt-5000001ULL;PollLivePreviewFrame();CHECK(!g_aliveTraceLive&&!g_hasLiveFrame);
        CHECK(g_liveCols[0]==RGB(24,28,38)); /* never fake Alive as a gradient */
        fileAt=clockAt-5000000ULL;PollLivePreviewFrame();CHECK(g_aliveTraceLive);
        g_wantOff=TRUE;int before=reads;PollLivePreviewFrame();CHECK(reads==before&&!g_aliveTraceLive&&!g_hasLiveFrame);
        g_wantOff=FALSE;engineAlive=FALSE;PollLivePreviewFrame();CHECK(reads==before&&!g_aliveTraceLive&&!g_hasLiveFrame);
        engineAlive=TRUE;disk=NULL;PollLivePreviewFrame();CHECK(!g_aliveTraceLive&&!g_hasLiveFrame);
        fileAt=clockAt;disk="4;123456abcdef555555000000";PollLivePreviewFrame();CHECK(g_hasLiveFrame&&!g_aliveTraceLive);
        Encode();frame[strlen(frame)-2]='x';PollLivePreviewFrame();CHECK(!g_aliveTraceLive);
    } else if(!strcmp(scenario,"drawing")) {
        words[51]=words[107]=0;words[64]=9;Encode();PollLivePreviewFrame();
        for(int dpi=96;dpi<=192;dpi+=24) for(int width=644;width<=1144;width+=250) {
            Draw(width,dpi);CHECK(texts==10&&circles==0&&bars==4);
            CHECK(HasText(L"Doing: Tracking")&&HasText(L"Energy: 78%")&&HasText(L"Interest: 63%")&&!HasText(L"Boredom:")&&!HasText(L"Engagement:"));
            CHECK(HasText(L"Shared")||HasText(L"shared"));
            CHECK(!HasText(L"Network winner")&&!HasText(L"H01")&&!HasText(L"probabilities"));
            CHECK(HasText(L"Why:")&&HasText(L"Head: 25%")&&HasText(L"not human emotion"));
        }
        g_tab=1;Draw(764,96);CHECK(HasText(L"Doing: Listening - gentle sway")&&HasText(L"Head: 75%"));
        /* Separate saved effects/speed/Reverse/Mirror/Loop do not split Alive. */
        g_cfg.bar.effectIdx=1;g_cfg.bar.speed=80;g_cfg.bar.mirror=g_cfg.bar.reverse=1;
        Draw(764,96);CHECK(bars==4&&HasText(L"Doing: Listening"));
        g_cfg.bar.on=0;Draw(764,96);CHECK(bars==0&&HasText(L"No current Alive activity"));g_cfg.bar.on=1;
        g_aliveTraceLive=FALSE;Draw(764,96);CHECK(bars==0&&HasText(L"stale data stays blank"));g_aliveTraceLive=TRUE;
        g_aliveTrace.group[1].flags|=4;Draw(764,96);CHECK(bars==0);g_aliveTrace.group[1].flags&=~4;
        g_cfg.masterBrightness=0;Draw(764,96);CHECK(bars==0);g_cfg.masterBrightness=100;
        g_cfg.kbd.effectIdx=1;Draw(764,96);CHECK(bars==0);
        g_cfg.bar.effectIdx=0;g_aliveTrace.owner=2;Draw(764,96);CHECK(bars==4&&HasText(L"palette: Bar"));
        g_aliveTrace.owner=1;Draw(764,96);CHECK(bars==0); // previous owner snapshot is not current
    } else if(!strcmp(scenario,"behaviour-drawing")) {
        PollLivePreviewFrame();
        for(int stage=0;stage<5;stage++) for(int reason=0;reason<=13;reason++) {
            g_aliveTrace.group[0].stage=stage;g_aliveTrace.group[0].reason=reason;g_aliveTrace.group[0].event=reason;
            Draw(644,96);CHECK(texts==10&&circles==0&&bars==4&&HasText(L"Energy: 78%"));
            CHECK(HasText(L"Interest: 63%")&&!HasText(L"Boredom:")&&!HasText(L"Engagement:"));
            CHECK(HasText(L"Sound gate:")&&HasText(L"Background / brief spikes are filtered"));
            CHECK(HasText(L"keyboard width")&&HasText(L"Animation state, not human emotion"));
            if(stage) CHECK(HasText(L"Doing: Resting"));
            if(reason==11) CHECK(HasText(L"Why: input switched Off"));
            if(reason==13) CHECK(HasText(L"Why: strong new signal"));
        }
        for(int front=0;front<1000;front+=125) for(int loop=0;loop<2;loop++) for(int u=0;u<=1000;u+=10) {
            int q=AliveBarPosition(u,front,loop);CHECK(q>=0&&q<=1000);
            if(u==500) CHECK(q==front);
        }
        g_tab=1;g_aliveTrace.group[1].flags=9;g_aliveTrace.group[1].stage=0;g_aliveTrace.barFront=125;
        for(int style=0;style<3;style++) {
            g_aliveTrace.listeningStyle=style;Draw(764,96);CHECK(HasText(L"Head: 38% of bar path"));
            CHECK(HasText(style==0?L"gentle sway":style==1?L"rhythm following":L"startled recoil"));
        }
        g_aliveTrace.group[1].mode=2;Draw(764,96);CHECK(HasText(L"Doing: Playing"));

    } else if(!strcmp(scenario,"bar-mirror")) {
        for(int dpi=96;dpi<=192;dpi+=24) for(int width=644;width<=1144;width+=250)
        for(int n=0;n<=12;n++) for(int mapped=0;mapped<2;mapped++) {
            circles=tracks=0;drawingArea=(RECT){0,0,S(width,dpi),S(220,dpi)};
            float cx=S(width/2,dpi),cy=S(100,dpi),radius=S(44,dpi),dot=S(9,dpi);
            g_barLayoutN=mapped?n:0;
            for(int i=0;i<64;i++) g_liveCols[i]=RGB(i+1,70+i,140+i);
            for(int i=0;i<n;i++) {g_barOrder[i]=4+n-1-i;g_barQ[i]=i/(double)n;}
            DrawBarPreview(NULL,S(width,dpi),S(220,dpi),4,n,cx,cy,radius,dot,dpi,0,S(220,dpi));
            CHECK(circles==n&&tracks==(n>0));
            for(int i=0;i<n;i++) {
                double frac=i/(double)n,angle=6.283185307179586*frac;
                CHECK(fabs(circleX[i]-(cx-radius*sin(angle)))<0.001&&fabs(circleY[i]-(cy-radius*cos(angle)))<0.001);
                CHECK(circleFill[i]==g_liveCols[mapped?g_barOrder[i]:4+i]);
            }
            if(n==12) {CHECK(circleX[3]<cx&&circleX[9]>cx&&circleY[0]<cy&&circleY[6]>cy);}
        }
        // Nonuniform layout changes positions, never which colour a lamp owns.
        circles=tracks=0;drawingArea=(RECT){0,0,764,220};g_barLayoutN=4;
        g_barQ[0]=0.0;g_barQ[1]=0.17;g_barQ[2]=0.5;g_barQ[3]=0.86;
        g_barOrder[0]=7;g_barOrder[1]=6;g_barOrder[2]=5;g_barOrder[3]=4;
        DrawBarPreview(NULL,764,220,4,4,382,100,44,9,96,0,220);
        CHECK(circleFill[1]==g_liveCols[6]&&circleX[1]<382&&circleX[3]>382);
        CHECK(g_barQ[1]==0.17&&g_barOrder[1]==6&&g_cfg.inputs.cameraMirror==0);
    } else if(!strcmp(scenario,"position")) {
        words[64]=9;Encode();PollLivePreviewFrame();
        for(int dpi=96;dpi<=192;dpi+=24) for(int width=644;width<=1144;width+=250) {
            Position(width,dpi);CHECK(circles==2 && bars==1 && texts==2);
            CHECK(HasText(L"Keyboard width: Current (blue) 25%")&&HasText(L"Destination (gold ring) 90%"));
            CHECK(circleFill[0]==COL_CARD && circleBorder[0]==COL_WARN && circleFill[1]==COL_ACCENT && circleBorder[1]==COL_ACCENT);
            int l=drawingArea.left+S(9,dpi),r=drawingArea.right-S(9,dpi);
            CHECK(circleX[0]==l+(r-l)*900/1000 && circleX[1]==l+(r-l)*250/1000);
            CHECK(circleRadius[0]>circleRadius[1] && circleY[0]==circleY[1]);
            for(int edge=0;edge<=1000;edge+=1000) {g_aliveTrace.group[0].position=edge;g_aliveTrace.group[0].goal=edge;Position(width,dpi);CHECK(circles==2&&circleX[0]==circleX[1]);}
            g_aliveTrace.group[0].position=250;g_aliveTrace.group[0].goal=900;
        }
        g_tab=1;g_aliveTrace.barFront=125;Position(764,96);
        CHECK(HasText(L"Bar path: Current (blue) 38%") && HasText(L"Destination (gold ring) 53%") && HasText(L"Front anchor: 13% (not measured)"));
        int l=drawingArea.left+9,r=drawingArea.right-9;
        CHECK(circleX[0]==l+(r-l)*525/1000 && circleX[1]==l+(r-l)*375/1000);
        g_aliveTrace.group[1].position=375;g_aliveTrace.group[1].goal=376;Position(764,96);
        CHECK(HasText(L"Loop seam: 0 = 100%")&&circleX[1]==l); // seam wraps, not an invented long path
        g_wantOff=TRUE;Position(764,96);CHECK(circles==0 && bars==0);g_wantOff=FALSE;
        g_aliveTraceLive=FALSE;Position(764,96);CHECK(circles==0 && bars==0);g_aliveTraceLive=TRUE;
        g_cfg.bar.on=0;Position(764,96);CHECK(circles==0);g_cfg.bar.on=1;
        g_cfg.bar.brightness=0;Position(764,96);CHECK(circles==0);g_cfg.bar.brightness=100;
        g_cfg.masterBrightness=0;Position(764,96);CHECK(circles==0);g_cfg.masterBrightness=100;
        g_aliveTrace.owner=2;Position(764,96);CHECK(circles==0);g_aliveTrace.owner=1;
        for(int bit=0;bit<4;bit++) {g_aliveTrace.group[1].flags=9^(1<<bit);Position(764,96);CHECK(circles==0);}
        g_aliveTrace.group[1].flags=9;g_cfg.kbd.effectIdx=1;Position(764,96);CHECK(circles==0);
        g_aliveTrace.owner=2;Position(764,96);CHECK(circles==2);
    } else CHECK(0);
    printf("Lighting Alive trace %s passed\n",scenario);return 0;
}
