/* Actual brightness registration with a synthetic INI/Win32 boundary.
   No desktop keyboard/clipboard/capture/settings or lighting hardware access. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
typedef unsigned int UINT;
typedef int BOOL;
typedef void *HWND;
#define MAX_PATH 260
#define MOD_ALT 1u
#define MOD_CONTROL 2u
#define MOD_SHIFT 4u
#define MOD_WIN 8u
#define MOD_NOREPEAT 0x4000u
#define VK_SNAPSHOT 0x2cu
static const char *scenario;
#define CHECK(c) do {if(!(c)){fprintf(stderr,"Capture shortcut %s line %d: %s\n",scenario,__LINE__,#c);exit(1);}}while(0)
typedef struct {int id;UINT modifiers,key;} Binding;
static Binding calls[8];
static unsigned used,readCount;
static UINT upMod,upKey,dnMod,dnKey;
static int useDefaults,failFirstUp,failFirstDown,failAll;
static HWND owner=(HWND)1;
static void PresetPath(wchar_t *path){wcscpy(path,L"synthetic-presets");}
static UINT GetPrivateProfileIntW(const wchar_t *section,const wchar_t *key,UINT fallback,const wchar_t *path){
    CHECK(!wcscmp(section,L"Keys") && !wcscmp(path,L"synthetic-presets"));readCount++;
    if(!wcscmp(key,L"UpMod")){CHECK(fallback==(MOD_CONTROL|MOD_ALT));return useDefaults?fallback:upMod;}
    if(!wcscmp(key,L"UpKey")){CHECK(fallback==0x26u);return useDefaults?fallback:upKey;}
    if(!wcscmp(key,L"DownMod")){CHECK(fallback==(MOD_CONTROL|MOD_ALT));return useDefaults?fallback:dnMod;}
    CHECK(!wcscmp(key,L"DownKey") && fallback==0x28u);return useDefaults?fallback:dnKey;
}
static BOOL RegisterHotKey(HWND hwnd,int id,UINT modifiers,UINT key){
    CHECK(hwnd==owner && (id==1||id==2) && used<8);
    calls[used++]=(Binding){id,modifiers,key};
    if(failAll)return 0;
    if(id==1 && failFirstUp){failFirstUp=0;return 0;}
    if(id==2 && failFirstDown){failFirstDown=0;return 0;}
    return 1;
}
#include "lighting_capture_shortcuts_subject.h"
static void reset(void){used=readCount=0;useDefaults=failFirstUp=failFirstDown=failAll=0;upMod=dnMod=MOD_CONTROL|MOD_ALT;upKey=0x26;dnKey=0x28;memset(calls,0,sizeof(calls));}
static void check(unsigned index,int id,UINT modifiers,UINT key){CHECK(index<used);CHECK(calls[index].id==id && calls[index].modifiers==modifiers && calls[index].key==key);}
/* Independent fixed modifier table, including MOD_NOREPEAT/unknown-bit probes.
   Only low-nibble 12/13/14/15 contain BOTH Windows and Shift. */
static int reserved(UINT modifiers,UINT key){
    static const unsigned char snippingModifiers[16]={0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1};
    return key==0x2cu || ((key==0x53u || key==0x52u) && snippingModifiers[modifiers&15u]);
}
static void run(void){
    UINT before[]={upMod,upKey,dnMod,dnKey};RegisterBrightnessHotkeys(owner);CHECK(readCount==4);
    CHECK(upMod==before[0] && upKey==before[1] && dnMod==before[2] && dnKey==before[3]);
    for(unsigned i=0;i<used;i++)CHECK(!reserved(calls[i].modifiers,calls[i].key));
}
int main(int argc,char **argv){
    CHECK(argc==2);scenario=argv[1];reset();
    if(!strcmp(scenario,"defaults")){
        useDefaults=1;run();CHECK(used==2);check(0,1,MOD_CONTROL|MOD_ALT,0x26);check(1,2,MOD_CONTROL|MOD_ALT,0x28);
    }else if(!strcmp(scenario,"snapshot")){
        for(UINT modifiers=0;modifiers<32;modifiers++)for(int side=0;side<3;side++){
            reset();if(side!=1){upKey=VK_SNAPSHOT;upMod=modifiers|MOD_NOREPEAT;}if(side!=0){dnKey=VK_SNAPSHOT;dnMod=modifiers;}
            run();CHECK(used==2);check(0,1,MOD_CONTROL|MOD_ALT,side!=1?0x74:0x26);check(1,2,MOD_CONTROL|MOD_ALT,side!=0?0x75:0x28);
        }
        reset();upKey=dnKey=VK_SNAPSHOT;upMod=dnMod=0;run();CHECK(used==2);check(0,1,MOD_CONTROL|MOD_ALT,0x74);check(1,2,MOD_CONTROL|MOD_ALT,0x75);
    }else if(!strcmp(scenario,"snipping")){
        const UINT keys[]={'S','R'};
        for(unsigned k=0;k<2;k++)for(UINT extra=0;extra<32;extra++)for(int side=0;side<3;side++){
            reset();if(side!=1){upKey=keys[k];upMod=MOD_WIN|MOD_SHIFT|MOD_NOREPEAT|extra;}if(side!=0){dnKey=keys[k];dnMod=MOD_WIN|MOD_SHIFT|extra;}
            run();CHECK(used==2);check(0,1,MOD_CONTROL|MOD_ALT,side!=1?0x74:0x26);check(1,2,MOD_CONTROL|MOD_ALT,side!=0?0x75:0x28);
        }
    }else if(!strcmp(scenario,"custom")){
        const UINT modifiers[]={0,MOD_CONTROL,MOD_SHIFT,MOD_WIN,MOD_CONTROL|MOD_SHIFT,MOD_WIN|MOD_CONTROL,MOD_NOREPEAT|MOD_SHIFT};
        const UINT keys[]={'S','R'};
        for(unsigned k=0;k<2;k++)for(unsigned i=0;i<sizeof(modifiers)/sizeof(*modifiers);i++){
            reset();upKey=dnKey=keys[k];upMod=dnMod=modifiers[i];run();CHECK(used==2);check(0,1,modifiers[i],keys[k]);check(1,2,modifiers[i],keys[k]);
        }
        reset();upKey=0x73;upMod=MOD_WIN|MOD_SHIFT;dnKey=0x76;dnMod=MOD_CONTROL|MOD_SHIFT;run();CHECK(used==2);check(0,1,upMod,upKey);check(1,2,dnMod,dnKey);
    }else if(!strcmp(scenario,"matrix")){
        for(UINT key=0;key<256;key++)for(UINT mods=0;mods<32;mods++)for(unsigned repeat=0;repeat<2;repeat++){
            UINT modifiers=mods|(repeat?MOD_NOREPEAT:0);
            CHECK(!!IsWindowsCaptureShortcut(modifiers,key)==reserved(modifiers,key));
            for(int side=0;side<3;side++){
                reset();if(side!=1){upKey=key;upMod=modifiers;}if(side!=0){dnKey=key;dnMod=modifiers;}
                run();CHECK(used==2);
                check(0,1,reserved(upMod,upKey)?(MOD_CONTROL|MOD_ALT):upMod,reserved(upMod,upKey)?0x74:upKey);
                check(1,2,reserved(dnMod,dnKey)?(MOD_CONTROL|MOD_ALT):dnMod,reserved(dnMod,dnKey)?0x75:dnKey);
            }
        }
    }else if(!strcmp(scenario,"failures")){
        failFirstUp=failFirstDown=1;run();CHECK(used==4);check(0,1,MOD_CONTROL|MOD_ALT,0x26);check(1,1,MOD_CONTROL|MOD_ALT,0x74);check(2,2,MOD_CONTROL|MOD_ALT,0x28);check(3,2,MOD_CONTROL|MOD_ALT,0x75);
        reset();upKey=dnKey=VK_SNAPSHOT;failAll=1;run();CHECK(used==2);check(0,1,MOD_CONTROL|MOD_ALT,0x74);check(1,2,MOD_CONTROL|MOD_ALT,0x75);
        const UINT keys[]={'S','R'};
        for(unsigned k=0;k<2;k++){
            reset();upKey=dnKey=keys[k];upMod=dnMod=MOD_WIN|MOD_SHIFT;failAll=1;run();CHECK(used==2);check(0,1,MOD_CONTROL|MOD_ALT,0x74);check(1,2,MOD_CONTROL|MOD_ALT,0x75);
        }
        reset();failAll=1;run();CHECK(used==4);
    }else CHECK(0);
    printf("Lighting capture shortcuts %s passed\n",scenario);return 0;
}
