/* Actual native numeric status reader/parser, with synthetic disk/time/tray.
   No UI, engine, owner files, cameras or audio endpoints are accessed. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
typedef int BOOL;
typedef unsigned int UINT;
typedef unsigned int DWORD;
typedef struct {uint32_t dwLowDateTime,dwHighDateTime;} FILETIME;
typedef struct {FILETIME ftLastWriteTime;} WIN32_FILE_ATTRIBUTE_DATA;
typedef union {struct {uint32_t LowPart,HighPart;};uint64_t QuadPart;} ULARGE_INTEGER;
#define FALSE 0
#define TRUE 1
#define GetFileExInfoStandard 0
#define NIF_TIP 4
#define NIM_MODIFY 1
static const char *scenario;
#define CHECK(c) do {if(!(c)){fprintf(stderr,"Alive status %s line %d: %s\n",scenario,__LINE__,#c);exit(1);}} while(0)
static wchar_t g_sensorText[224],g_sensorPath[2];
static int g_sensorActivity=-1,g_sensorSound=-1,g_sensorMovement=-1;
static int g_sensorLight=-1,g_sensorCamera,g_sensorMic;
static struct {struct {int camera,headTracking;} inputs;} g_cfg;
static BOOL g_wantOff,g_trayVisible=TRUE,engineAlive=TRUE;
static struct {wchar_t szTip[128];UINT uFlags;} g_nid={{0},17};
static uint64_t clockAt=1000000000ULL,fileAt=1000000000ULL;
static const char *disk;
static int notifications,reads;
static BOOL IsEngineAlive(void) {return engineAlive;}
static BOOL GetFileAttributesExW(const wchar_t *path,int kind,WIN32_FILE_ATTRIBUTE_DATA *attrs) {
    (void)path;(void)kind;
    attrs->ftLastWriteTime=(FILETIME){(uint32_t)fileAt,(uint32_t)(fileAt>>32)};
    return disk!=NULL;
}
static void GetSystemTimeAsFileTime(FILETIME *value) {*value=(FILETIME){(uint32_t)clockAt,(uint32_t)(clockAt>>32)};}
static char *ReadFileUtf8(const wchar_t *path,DWORD *size) {
    (void)path;reads++;*size=(DWORD)strlen(disk);
    char *copy=malloc(*size+1);CHECK(copy);memcpy(copy,disk,*size+1);return copy;
}
static void Shell_NotifyIconW(UINT action,void *data) {
    (void)data;CHECK(action==NIM_MODIFY&&g_nid.uFlags==NIF_TIP);notifications++;
}
#include "lighting_alive_status_subject.h"
static void Fixture(void) {
    engineAlive=TRUE;g_wantOff=FALSE;g_trayVisible=TRUE;clockAt=fileAt=1000000000ULL;reads=notifications=0;
    disk="{\"CameraState\":3,\"MicState\":1,\"Light\":450,\"Factor\":650,\"Mood\":1,\"Activity\":620,\"Sound\":540,\"Movement\":425}";
    g_nid.uFlags=17;
}
int main(int argc,char **argv) {
    CHECK(argc==2);scenario=argv[1];Fixture();
    if(!strcmp(scenario,"meters")) {
        PollSensorStatus();
        CHECK(g_sensorActivity==620&&g_sensorSound==540&&g_sensorMovement==425);
        CHECK(g_sensorCamera==3&&g_sensorMic==1&&g_sensorLight==450);
        CHECK(wcsstr(g_sensorText,L"Camera: ACTIVE")&&wcsstr(g_nid.szTip,L"Mic opening"));
        CHECK(notifications==1&&g_nid.uFlags==17);
        CHECK(wcsstr(g_sensorText,L"Alive Keys: off / Bar: off")); /* compatible old bridge */
        disk="{\"KeysMode\":1,\"BarMode\":3}";PollSensorStatus();
        CHECK(wcsstr(g_sensorText,L"Alive Keys: Playing / Bar: Listening"));
        disk="{\"KeysMode\":2,\"BarMode\":0}";PollSensorStatus();
        CHECK(wcsstr(g_sensorText,L"Alive Keys: Tracking / Bar: Resting"));
        const char *invalidModes[]={"-2","4","2147483648","\"3\"","true","1.2","null"};
        for(unsigned i=0;i<sizeof(invalidModes)/sizeof(invalidModes[0]);i++) {
            char value[160];snprintf(value,sizeof(value),"{\"KeysMode\":%s,\"BarMode\":%s}",invalidModes[i],invalidModes[i]);
            disk=value;PollSensorStatus();CHECK(wcsstr(g_sensorText,L"Alive Keys: off / Bar: off"));
        }
        disk="{\"Activity\":0,\"Sound\":1000,\"Movement\":1,\"nested\":{\"Activity\":900}}";
        PollSensorStatus();CHECK(g_sensorActivity==0&&g_sensorSound==1000&&g_sensorMovement==1);
        const char *bad[]={"\"400\"","-1","1001","true","4.5","null","2147483648"};
        for(unsigned i=0;i<sizeof(bad)/sizeof(bad[0]);i++) {
            char value[200];snprintf(value,sizeof(value),"{\"Activity\":%s,\"Sound\":%s,\"Movement\":%s}",bad[i],bad[i],bad[i]);
            disk=value;PollSensorStatus();CHECK(g_sensorActivity==-1&&g_sensorSound==-1&&g_sensorMovement==-1);
        }
        disk="{\"CameraState\":3,\"Light\":500}";PollSensorStatus();
        CHECK(g_sensorActivity==-1&&g_sensorSound==-1&&g_sensorMovement==-1&&g_sensorLight==500); /* old bridge */
        disk="{\"Activity\":700,";PollSensorStatus();CHECK(g_sensorActivity==-1&&g_sensorCamera==0);
    } else if(!strcmp(scenario,"head")) {
        g_cfg.inputs.camera=g_cfg.inputs.headTracking=1;
        disk="{\"HeadState\":3}";PollSensorStatus();CHECK(wcsstr(g_sensorText,L"Face: TRACKED"));
        disk="{\"HeadState\":8}";PollSensorStatus();CHECK(wcsstr(g_sensorText,L"Face: stale"));
        disk="{\"HeadState\":9}";PollSensorStatus();CHECK(wcsstr(g_sensorText,L"Face: unavailable"));
        g_cfg.inputs.headTracking=0;disk="{\"HeadState\":6}";PollSensorStatus();CHECK(wcsstr(g_sensorText,L"Face: stopping"));
        disk="{\"HeadState\":3}";PollSensorStatus();CHECK(!wcsstr(g_sensorText,L"Face:"));
    } else if(!strcmp(scenario,"freshness")) {
        PollSensorStatus();CHECK(g_sensorActivity==620);int before=reads;
        fileAt=clockAt-40000001;PollSensorStatus();
        CHECK(reads==before&&g_sensorActivity==-1&&g_sensorSound==-1&&g_sensorMovement==-1&&g_sensorLight==-1&&g_sensorCamera==0);
        fileAt=clockAt+1;PollSensorStatus();CHECK(reads==before&&g_sensorActivity==-1);
        fileAt=clockAt-40000000;PollSensorStatus();CHECK(g_sensorActivity==620);
        before=reads;g_wantOff=TRUE;PollSensorStatus();CHECK(reads==before&&g_sensorActivity==-1);
        g_wantOff=FALSE;engineAlive=FALSE;PollSensorStatus();CHECK(reads==before&&g_sensorActivity==-1);
        engineAlive=TRUE;disk=NULL;PollSensorStatus();CHECK(reads==before&&g_sensorActivity==-1);
        g_trayVisible=FALSE;before=notifications;PollSensorStatus();CHECK(notifications==before);
    } else CHECK(FALSE);
    printf("Lighting Alive status %s passed\n",scenario);return 0;
}
