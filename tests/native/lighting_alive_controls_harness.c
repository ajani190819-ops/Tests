/* Actual native sensor actions; synthetic confirmations/status/save sink.
   No Win32 UI, owner preferences, camera/microphone or engine are accessed. */
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <wchar.h>
typedef int BOOL;
typedef void *HWND;
typedef struct {int left,top,right,bottom;} RECT;
#define TRUE 1
#define FALSE 0
#define IDYES 6
#define IDNO 7
#define MB_YESNO 4
#define MB_DEFBUTTON2 0x100
#define MB_ICONQUESTION 0x20
#define MB_OK 0
#define MB_ICONINFORMATION 0x40
enum {HIT_INPUT_COMPUTER=1,HIT_INPUT_PLAYBACK,HIT_INPUT_MIC,HIT_INPUT_CAMERA,HIT_INPUT_AUTO,HIT_INPUT_OPTIONS};
static const char *scenario;
#define CHECK(c) do {if(!(c)){fprintf(stderr,"Alive controls %s line %d: %s\n",scenario,__LINE__,#c);exit(1);}}while(0)
#include "alive_settings.h"
static struct {SensorCfg inputs;} g_cfg;
static int g_sensorLight=-1,answer=IDNO,prompts,flags,saves,menus,answerSequence[2],answerCount,answerIndex;
static int MessageBoxW(HWND hwnd,const wchar_t *text,const wchar_t *title,int style) {
    (void)hwnd;(void)title;CHECK(text&&wcslen(text)>20);prompts++;flags=style;return answerIndex<answerCount?answerSequence[answerIndex++]:answer;
}
static void PollSensorStatus(void) {}
static void FlushLiveApply(void) {saves++;}
static void InvalidateRect(HWND hwnd,const RECT *rect,BOOL erase) {(void)hwnd;(void)rect;(void)erase;}
static void OpenAliveMenu(HWND hwnd,RECT anchor) {(void)hwnd;(void)anchor;menus++;}
static int microphoneProbes;
static void OpenMicrophoneProbe(HWND hwnd) {(void)hwnd;microphoneProbes++;}
#include "lighting_alive_controls_subject.h"
int main(int argc,char **argv) {
    CHECK(argc==2);scenario=argv[1];g_cfg.inputs=DefaultSensorCfg();RECT rc={0};
    if(!strcmp(scenario,"consent")) {
        HandleAliveControl(NULL,HIT_INPUT_MIC,rc);
        CHECK(!g_cfg.inputs.microphone&&prompts==1&&saves==0&&(flags&MB_DEFBUTTON2));
        HandleAliveControl(NULL,HIT_INPUT_CAMERA,rc);
        CHECK(!g_cfg.inputs.camera&&prompts==2&&saves==0&&(flags&MB_DEFBUTTON2));
        HandleAliveControl(NULL,HIT_INPUT_AUTO,rc);
        CHECK(!g_cfg.inputs.camera&&!g_cfg.inputs.automatic&&prompts==3&&saves==0);
        answer=IDYES;HandleAliveControl(NULL,HIT_INPUT_MIC,rc);
        CHECK(g_cfg.inputs.microphone&&!g_cfg.inputs.camera&&saves==1);
        HandleAliveControl(NULL,HIT_INPUT_AUTO,rc);
        CHECK(g_cfg.inputs.camera&&g_cfg.inputs.automatic&&g_cfg.inputs.microphone&&saves==2);
        int before=prompts;
        HandleAliveControl(NULL,HIT_INPUT_CAMERA,rc);
        CHECK(!g_cfg.inputs.camera&&!g_cfg.inputs.automatic&&g_cfg.inputs.microphone&&prompts==before);
        HandleAliveControl(NULL,HIT_INPUT_MIC,rc);
        CHECK(!g_cfg.inputs.microphone&&prompts==before);
        HandleAliveControl(NULL,HIT_INPUT_COMPUTER,rc);
        HandleAliveControl(NULL,HIT_INPUT_PLAYBACK,rc);
        CHECK(!g_cfg.inputs.computer&&g_cfg.inputs.playback&&!g_cfg.inputs.microphone&&!g_cfg.inputs.camera&&prompts==before);
        int saved=saves;HandleAliveControl(NULL,HIT_INPUT_OPTIONS,rc);CHECK(menus==1&&saves==saved);
    } else if(!strcmp(scenario,"microphone-probe")) {
        SensorCfg before=g_cfg.inputs;HandleAliveMenu(NULL,122);
        CHECK(microphoneProbes==1 && saves==0 && prompts==0 && !memcmp(&before,&g_cfg.inputs,sizeof(before)));
        g_cfg.inputs.microphone=TRUE;g_cfg.inputs.camera=TRUE;before=g_cfg.inputs;
        HandleAliveMenu(NULL,122);CHECK(microphoneProbes==2 && saves==0 && prompts==0 && !memcmp(&before,&g_cfg.inputs,sizeof(before)));
    } else if(!strcmp(scenario,"head-consent")) {
        CHECK(!g_cfg.inputs.headTracking);HandleAliveMenu(NULL,121);
        CHECK(!g_cfg.inputs.headTracking&&!g_cfg.inputs.camera&&prompts==1&&saves==0&&(flags&MB_DEFBUTTON2));
        answerSequence[0]=IDYES;answerSequence[1]=IDNO;answerCount=2;HandleAliveMenu(NULL,121);
        CHECK(!g_cfg.inputs.headTracking&&!g_cfg.inputs.camera&&prompts==3&&saves==0);
        answer=IDYES;HandleAliveMenu(NULL,121);
        CHECK(g_cfg.inputs.headTracking&&g_cfg.inputs.camera&&prompts==5&&saves==1&&!g_cfg.inputs.automatic&&!g_cfg.inputs.microphone);
        HandleAliveMenu(NULL,121);CHECK(!g_cfg.inputs.headTracking&&g_cfg.inputs.camera&&prompts==5&&saves==2);
        HandleAliveMenu(NULL,121);CHECK(g_cfg.inputs.headTracking&&prompts==6&&saves==3);
        HandleAliveControl(NULL,HIT_INPUT_CAMERA,rc);CHECK(!g_cfg.inputs.camera&&!g_cfg.inputs.headTracking&&prompts==6);
    } else if(!strcmp(scenario,"calibration")) {
        g_cfg.inputs.microphone=TRUE;g_cfg.inputs.camera=TRUE;
        HandleAliveMenu(NULL,0);CHECK(!g_cfg.inputs.cameraMirror);
        g_sensorLight=-1;int saved=saves;HandleAliveMenu(NULL,30);CHECK(saves==saved);
        g_sensorLight=200;HandleAliveMenu(NULL,30);CHECK(g_cfg.inputs.dark==200&&g_cfg.inputs.bright==800);
        g_sensorLight=220;saved=saves;HandleAliveMenu(NULL,31);CHECK(g_cfg.inputs.bright==800&&saves==saved&&prompts==1);
        g_sensorLight=700;HandleAliveMenu(NULL,31);CHECK(g_cfg.inputs.dark==200&&g_cfg.inputs.bright==700);
        HandleAliveMenu(NULL,12);HandleAliveMenu(NULL,22);CHECK(g_cfg.inputs.floor==20&&g_cfg.inputs.ceiling==80);
        HandleAliveMenu(NULL,32);CHECK(g_cfg.inputs.dark==100&&g_cfg.inputs.bright==800);
        CHECK(g_cfg.inputs.camera&&g_cfg.inputs.microphone&&!g_cfg.inputs.automatic); /* reset never changes consent */
        g_cfg.inputs.camera=g_cfg.inputs.microphone=FALSE;
        HandleAliveMenu(NULL,32);CHECK(!g_cfg.inputs.camera&&!g_cfg.inputs.microphone);
    } else if(!strcmp(scenario,"behaviour-options")) {
        CHECK(g_cfg.inputs.clock&&g_cfg.inputs.nightStart==23&&g_cfg.inputs.nightEnd==7&&g_cfg.inputs.barFront==500);
        CHECK(g_cfg.inputs.computer&&!g_cfg.inputs.playback&&!g_cfg.inputs.camera&&!g_cfg.inputs.microphone&&!g_cfg.inputs.automatic);
        HandleAliveMenu(NULL,40);CHECK(!g_cfg.inputs.clock);
        for(int h=0;h<24;h++) {
            HandleAliveMenu(NULL,50+h);CHECK(g_cfg.inputs.nightStart==h);
            HandleAliveMenu(NULL,80+h);CHECK(g_cfg.inputs.nightEnd==h);
        }
        for(int i=0;i<8;i++) {HandleAliveMenu(NULL,110+i);CHECK(g_cfg.inputs.barFront==i*125);}
        HandleAliveMenu(NULL,110);HandleAliveMenu(NULL,118);CHECK(g_cfg.inputs.barFront==990);
        HandleAliveMenu(NULL,119);CHECK(g_cfg.inputs.barFront==0);
        HandleAliveMenu(NULL,119);CHECK(g_cfg.inputs.barFront==10);
        CHECK(prompts==0&&g_cfg.inputs.floor==30&&g_cfg.inputs.ceiling==100&&g_cfg.inputs.dark==100&&g_cfg.inputs.bright==800);
        CHECK(g_cfg.inputs.computer&&!g_cfg.inputs.playback&&!g_cfg.inputs.camera&&!g_cfg.inputs.microphone&&!g_cfg.inputs.automatic);
        int saved=saves;HandleAliveMenu(NULL,49);HandleAliveMenu(NULL,74);HandleAliveMenu(NULL,104);HandleAliveMenu(NULL,120);CHECK(saves==saved);
        g_cfg.inputs.nightStart=-1;g_cfg.inputs.nightEnd=24;g_cfg.inputs.barFront=1000;NormalizeSensorCfg(&g_cfg.inputs);
        CHECK(g_cfg.inputs.nightStart==23&&g_cfg.inputs.nightEnd==7&&g_cfg.inputs.barFront==500);
    } else CHECK(false);
    printf("Lighting Alive controls %s passed\n",scenario);return 0;
}
