/* Actual library parser/formatter/CRUD/capture/apply with a deterministic disk.
   No owner files, Windows controls, device or sensor access. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <wchar.h>
#include <wctype.h>
#include <stdarg.h>
#include <math.h>
typedef int BOOL;
typedef uint32_t DWORD,COLORREF;
#define TRUE 1
#define FALSE 0
#define MAX_PATH 260
#define ZeroMemory(p,n) memset(p,0,n)
#define RGB(r,g,b) ((COLORREF)((r)|((g)<<8)|((b)<<16)))
#define GetRValue(c) ((c)&255)
#define GetGValue(c) (((c)>>8)&255)
#define GetBValue(c) (((c)>>16)&255)
static const char *scenario;
#define CHECK(c) do {if(!(c)){fprintf(stderr,"Library %s line %d: %s\n",scenario,__LINE__,#c);exit(1);}} while(0)
static int _wcsicmp(const wchar_t *a,const wchar_t *b) {
    while(*a && *b && towlower((wint_t)*a)==towlower((wint_t)*b)) {a++;b++;}
    return (int)towlower((wint_t)*a)-(int)towlower((wint_t)*b);
}
static int _snwprintf(wchar_t *out,size_t cap,const wchar_t *format,...) {
    wchar_t portable[512];size_t n=0;
    for(size_t i=0;format[i]&&n+3<512;i++) {portable[n++]=format[i];if(format[i]=='%'&&format[i+1]=='s') portable[n++]='l';}
    portable[n]=0;va_list args;va_start(args,format);int r=vswprintf(out,cap,portable,args);va_end(args);return r;
}
static wchar_t g_cfgDir[MAX_PATH]=L"C:\\Synthetic\\Prism";
static char disk[32769];static DWORD diskLen;
static BOOL exists,readable=TRUE,writable=TRUE;static int writes;
static char *ReadFileUtf8(const wchar_t *path,DWORD *len) {
    CHECK(wcsstr(path,L"\\colour-library.txt"));
    if(!exists || !readable) return NULL;
    char *out=malloc((size_t)diskLen+1);CHECK(out);memcpy(out,disk,diskLen);out[diskLen]=0;*len=diskLen;return out;
}
static BOOL FileExistsW(const wchar_t *path) {(void)path;return exists;}
static BOOL WriteAtomicUtf8(const wchar_t *path,const char *text) {
    CHECK(wcsstr(path,L"\\colour-library.txt"));writes++;
    if(!writable) return FALSE;
    CHECK(strlen(text)<sizeof(disk));strcpy(disk,text);diskLen=(DWORD)strlen(text);exists=TRUE;return TRUE;
}
#include "lighting_group_cfg_subject.h"
#include "colour_library_store.h"
typedef void *HWND;
typedef void *HBRUSH;
typedef intptr_t LPARAM;
#define CB_GETCURSEL 1
#define MB_YESNO 4
#define MB_ICONQUESTION 32
#define MB_DEFBUTTON2 256
#define IDYES 6
#define IDNO 7
static struct {GroupCfg kbd,bar;BOOL link;} g_cfg;
#include "lighting_library_ui_types.h"
static wchar_t inputName[48],statusText[256];
static int chosenBand,confirm=IDYES,confirmCalls,refreshes;
static intptr_t SendDlgItemMessageW(HWND hwnd,int id,int msg,int w,int l) {
    (void)hwnd;(void)w;(void)l;CHECK(id==LIB_BAND&&msg==CB_GETCURSEL);return chosenBand;
}
static int GetDlgItemTextW(HWND hwnd,int id,wchar_t *out,int cap) {
    (void)hwnd;CHECK(id==LIB_NAME&&cap==48);wcsncpy(out,inputName,(size_t)cap);out[cap-1]=0;return (int)wcslen(out);
}
static void SetDlgItemTextW(HWND hwnd,int id,const wchar_t *text) {
    (void)hwnd;
    if(id==LIB_STATUS) {wcsncpy(statusText,text,255);statusText[255]=0;}
    else {CHECK(id==LIB_NAME);wcsncpy(inputName,text,47);inputName[47]=0;}
}
static int MessageBoxW(HWND hwnd,const wchar_t *message,const wchar_t *title,int flags) {
    (void)hwnd;CHECK(message[0]&&title[0]&&(flags&MB_DEFBUTTON2));confirmCalls++;return confirm;
}
static void ColourDialogList(HWND hwnd,ColourDialog *ctx) {(void)hwnd;(void)ctx;refreshes++;}
#include "lighting_library_ui_subject.h"
static GroupCfg Group(void) {
    GroupCfg g;memset(&g,0,sizeof(g));g.on=TRUE;g.effectIdx=3;g.speed=17;g.brightness=0;
    g.mirror=TRUE;g.reverse=TRUE;g.equalise=FALSE;g.loop=TRUE;g.swatchCount=8;
    g.white[0]=100;g.white[1]=84;g.white[2]=57;
    for(int i=0;i<8;i++) {g.swatches[i]=RGB(i*31,255-i*21,127+i*15);g.widths[i]=0.25+3.75*i/7.0;}
    g.widths[3]=1.2345678901234567;return g;
}
static SavedColour Entry(const wchar_t *name,int band) {
    GroupCfg g=Group();SavedColour e;CHECK(CaptureLibraryColour(&e,&g,band));CHECK(ColourName(e.name,name));return e;
}
static void Seal(const char *body,char *out) {
    size_t len=strlen(body);memcpy(out,body,len);snprintf(out+len,16,"!%08X\n",(unsigned)ColourLibraryCheck(body,len));
}
static void Corrupt(const char *body) {
    char text[2048];Seal(body,text);ColourLibrary out,before;memset(&out,0x52,sizeof(out));before=out;
    CHECK(!ParseColourLibrary(text,strlen(text),&out));CHECK(!memcmp(&out,&before,sizeof(out)));
}
static void Roundtrip(void) {
    ColourLibrary lib;CHECK(LoadColourLibrary(&lib));CHECK(!lib.entry[0].name[0] && writes==0);
    SavedColour e=Entry(L"  Snow \x00E9 \xD83C\xDF19  ",-1);int slot=-1;
    CHECK(StoreColourLibrary(&lib,&slot,&e)==LIBRARY_OK && slot==0 && writes==1);
    char before[32769];strcpy(before,disk);ColourLibrary reopened;memset(&reopened,0x52,sizeof(reopened));
    CHECK(LoadColourLibrary(&reopened)&&SameSavedColour(&e,&reopened.entry[0]));
    CHECK(e.widths[3]==reopened.entry[0].widths[3]);
    CHECK(!wcscmp(reopened.entry[0].name,L"Snow \x00E9 \xD83C\xDF19"));
    char *formatted=FormatColourLibrary(&reopened);CHECK(formatted && !strcmp(formatted,before));free(formatted);
    e=Entry(L"Midnight",2);slot=-1;CHECK(StoreColourLibrary(&lib,&slot,&e)==LIBRARY_OK&&slot==1);
    CHECK(LoadColourLibrary(&reopened) && SameSavedColour(&e,&reopened.entry[1]) && reopened.entry[0].count==8);
    CHECK(strstr(disk,"PCL1\n")==disk && !strstr(disk,"Snow")); // names are data, never delimiters/code
}
static void Bounds(void) {
    ColourLibrary lib;CHECK(LoadColourLibrary(&lib));SavedColour e=Entry(L"Test",-1);int slot=-1;
    CHECK(StoreColourLibrary(&lib,&slot,&e)==LIBRARY_OK);size_t len=diskLen;
    ColourLibrary out;
    for(size_t n=0;n<len;n++) CHECK(!ParseColourLibrary(disk,n,&out));
    for(size_t n=0;n<len;n++) {char old=disk[n];disk[n]^=1;CHECK(!ParseColourLibrary(disk,len,&out));disk[n]=old;}
    CHECK(!ParseColourLibrary(NULL,len,&out));CHECK(!ParseColourLibrary(disk,len,NULL));
    CHECK(!ParseColourLibrary(disk,32769,&out));
    char *large=malloc(40001);CHECK(large);memcpy(large,"PCL1\n",5);memset(large+5,'0',39950);
    strcpy(large+39955,"\t0041\tFFFFFF,1\n");size_t body=strlen(large);
    snprintf(large+body,16,"!%08X\n",(unsigned)ColourLibraryCheck(large,body));
    CHECK(strlen(large)>32768&&!ParseColourLibrary(large,strlen(large),&out));free(large);
    const char *bad[]={"PCL2\n","PCL1\n\n","PCL1\n32\t0041\tFFFFFF,1\n","PCL1\n-1\t0041\tFFFFFF,1\n",
        "PCL1\n0x\t0041\tFFFFFF,1\n","PCL1\n0\t0041\tFFFFFF,1\n0\t0042\t000000,1\n",
        "PCL1\n0\t0041\tFFFFFF,1\n1\t0061\tFFFFFF,1\n","PCL1\n0\t\tFFFFFF,1\n",
        "PCL1\n0\t004\tFFFFFF,1\n","PCL1\n0\t0000\tFFFFFF,1\n","PCL1\n0\t004100000042\tFFFFFF,1\n","PCL1\n0\t000A\tFFFFFF,1\n",
        "PCL1\n0\tD800\tFFFFFF,1\n","PCL1\n0\tDC00\tFFFFFF,1\n","PCL1\n0\t00200041\tFFFFFF,1\n",
        "PCL1\n0\tGGGG\tFFFFFF,1\n","PCL1\n0\t0041\t\n","PCL1\n0\t0041\tFFFFFG,1\n",
        "PCL1\n0\t0041\tFFFFFF,0.2499\n","PCL1\n0\t0041\tFFFFFF,4.001\n","PCL1\n0\t0041\tFFFFFF,nan\n",
        "PCL1\n0\t0041\tFFFFFF,inf\n","PCL1\n0\t0041\tFFFFFF,1x\n","PCL1\n0\t0041\tFFFFFF,\n",
        "PCL1\n0\t0041\tFFFFFF,1;\n","PCL1\n0\t0041\tFFFFFF,1", "PCL1\n0\t0041\tFFFFFF,1\t\n",
        "PCL1\n0\t0041\tFFFFFF,1;FFFFFF,1;FFFFFF,1;FFFFFF,1;FFFFFF,1;FFFFFF,1;FFFFFF,1;FFFFFF,1;FFFFFF,1\n"};
    for(unsigned i=0;i<sizeof(bad)/sizeof(bad[0]);i++) Corrupt(bad[i]);
    char raw[2048];Seal("PCL1\n0\t0041\tFFFFFF,1\n",raw);size_t rawLen=strlen(raw);raw[8]=0;CHECK(!ParseColourLibrary(raw,rawLen,&out));
    wchar_t name[48],input[49];for(int i=0;i<48;i++) input[i]='X';input[48]=0;CHECK(!ColourName(name,input));
    input[47]=0;CHECK(ColourName(name,input)&&wcslen(name)==47);CHECK(!ColourName(name,L"\t  \t"));
    CHECK(!ColourName(name,L"bad\nname")&&!ColourName(name,L"bad\x0085name"));
    CHECK(!ColourName(name,L"\xD800X")&&!ColourName(name,L"\xDC00"));
    e=Entry(L"Test",0);e.count=9;CHECK(!ValidSavedColour(&e));e.count=0;CHECK(!ValidSavedColour(&e));
    e=Entry(L"Test",0);e.colours[0]|=0x1000000u;CHECK(!ValidSavedColour(&e));
}
static void Failures(void) {
    ColourLibrary lib;CHECK(LoadColourLibrary(&lib));SavedColour e=Entry(L"First",0);int slot=-1;
    CHECK(StoreColourLibrary(&lib,&slot,&e)==LIBRARY_OK);char before[32769];strcpy(before,disk);ColourLibrary view=lib;
    e=Entry(L"Second",1);slot=-1;writable=FALSE;
    CHECK(StoreColourLibrary(&lib,&slot,&e)==LIBRARY_IO && slot==-1);
    CHECK(!strcmp(disk,before)&&!memcmp(&lib,&view,sizeof(lib)));writable=TRUE;
    readable=FALSE;CHECK(StoreColourLibrary(&lib,&slot,&e)==LIBRARY_IO);CHECK(!strcmp(disk,before));readable=TRUE;
    disk[0]='x';CHECK(StoreColourLibrary(&lib,&slot,&e)==LIBRARY_IO && disk[0]=='x');strcpy(disk,before);
    e.name[0]=0;CHECK(StoreColourLibrary(&lib,&slot,&e)==LIBRARY_NAME && !strcmp(disk,before));
}
static void Names(void) {
    ColourLibrary lib;CHECK(LoadColourLibrary(&lib));SavedColour e=Entry(L"Snow",0);int slot=-1;
    CHECK(StoreColourLibrary(&lib,&slot,&e)==LIBRARY_OK);e=Entry(L"sNoW",1);slot=-1;
    CHECK(StoreColourLibrary(&lib,&slot,&e)==LIBRARY_NAME&&writes==1);
    e=Entry(L"Other",1);CHECK(StoreColourLibrary(&lib,&slot,&e)==LIBRARY_OK&&slot==1);
    e=lib.entry[1];wcscpy(e.name,L"SNOW");CHECK(StoreColourLibrary(&lib,&slot,&e)==LIBRARY_NAME&&writes==2);
    wcscpy(e.name,L"New name ; | = [OK]");CHECK(StoreColourLibrary(&lib,&slot,&e)==LIBRARY_OK);
    ColourLibrary reopened;CHECK(LoadColourLibrary(&reopened)&&SameSavedColour(&e,&reopened.entry[1]));
    CHECK(reopened.entry[0].count==1 && !wcscmp(reopened.entry[0].name,L"Snow"));
}
static void Full(void) {
    ColourLibrary lib;CHECK(LoadColourLibrary(&lib));
    for(int s=0;s<32;s++) {wchar_t name[48];swprintf(name,48,L"Entry %02d",s);SavedColour e=Entry(name,s%8);int slot=-1;CHECK(StoreColourLibrary(&lib,&slot,&e)==LIBRARY_OK&&slot==s);}
    ColourLibrary before=lib;SavedColour extra=Entry(L"Extra",0);int slot=-1;
    CHECK(StoreColourLibrary(&lib,&slot,&extra)==LIBRARY_FULL&&!memcmp(&lib,&before,sizeof(lib))&&writes==32);
    slot=15;extra=lib.entry[slot];extra.colours[0]=RGB(1,2,3);
    CHECK(StoreColourLibrary(&lib,&slot,&extra)==LIBRARY_OK&&SameSavedColour(&lib.entry[0],&before.entry[0]));
    CHECK(StoreColourLibrary(&lib,&slot,NULL)==LIBRARY_OK&&slot==-1&&!lib.entry[15].name[0]);
    extra=Entry(L"Replacement",-1);CHECK(StoreColourLibrary(&lib,&slot,&extra)==LIBRARY_OK&&slot==15);
    for(int s=0;s<32;s++) if(s!=15) CHECK(SameSavedColour(&lib.entry[s],&before.entry[s]));
}
static void Concurrent(void) {
    ColourLibrary a,b;CHECK(LoadColourLibrary(&a));SavedColour e=Entry(L"Original",0);int slot=-1;
    CHECK(StoreColourLibrary(&a,&slot,&e)==LIBRARY_OK);b=a;
    e=Entry(L"External new",1);slot=-1;CHECK(StoreColourLibrary(&b,&slot,&e)==LIBRARY_OK&&slot==1);
    e=Entry(L"Local new",2);slot=-1;CHECK(StoreColourLibrary(&a,&slot,&e)==LIBRARY_OK&&slot==2&&a.entry[1].name[0]);
    slot=0;e=b.entry[0];wcscpy(e.name,L"Changed externally");CHECK(StoreColourLibrary(&b,&slot,&e)==LIBRARY_OK&&b.entry[2].name[0]);
    char before[32769];strcpy(before,disk);slot=0;e=a.entry[0];e.colours[0]=0;
    CHECK(StoreColourLibrary(&a,&slot,&e)==LIBRARY_CHANGED&&!strcmp(before,disk));
    CHECK(StoreColourLibrary(&a,&slot,NULL)==LIBRARY_CHANGED&&!strcmp(before,disk));
    slot=32;CHECK(StoreColourLibrary(&a,&slot,&e)==LIBRARY_CHANGED);
}
static void Apply(void) {
    GroupCfg group=Group(),before=group;SavedColour e=Entry(L"Single",2);
    CHECK(ApplyLibraryColour(&e,&group,5));before.swatches[5]=e.colours[0];CHECK(!memcmp(&group,&before,sizeof(group)));
    CHECK(!ApplyLibraryColour(&e,&group,-1)&&!ApplyLibraryColour(&e,&group,8));CHECK(!memcmp(&group,&before,sizeof(group)));
    e=Entry(L"Palette",-1);e.count=3;e.colours[0]=RGB(255,255,255);e.widths[0]=4;
    CHECK(ApplyLibraryColour(&e,&group,-1));before.swatchCount=e.count;
    for(int c=0;c<e.count;c++) {before.swatches[c]=e.colours[c];before.widths[c]=e.widths[c];}
    CHECK(!memcmp(&group,&before,sizeof(group))); // includes exact Off, gains, effect/motion flags
    SavedColour capture;CHECK(CaptureLibraryColour(&capture,&group,-1)&&capture.count==3&&capture.widths[0]==4);
    CHECK(CaptureLibraryColour(&capture,&group,2)&&capture.count==1&&capture.widths[0]==1);
    CHECK(!CaptureLibraryColour(&capture,&group,-2)&&!CaptureLibraryColour(&capture,&group,3));
    e.widths[0]=NAN;CHECK(!ApplyLibraryColour(&e,&group,0)&&!memcmp(&group,&before,sizeof(group)));
}
static void UIActions(void) {
    ColourDialog ctx;memset(&ctx,0,sizeof(ctx));ctx.selected=-1;ctx.readable=TRUE;
    g_cfg.kbd=Group();g_cfg.bar=Group();g_cfg.bar.swatches[2]=RGB(7,8,9);chosenBand=2;
    GroupCfg before=g_cfg.kbd;CHECK(LoadColourLibrary(&ctx.lib));
    wcscpy(inputName,L"Swatch");ColourDialogStore(NULL,&ctx,LIB_SAVE_COLOUR);
    CHECK(ctx.selected==0&&ctx.lib.entry[0].count==1&&ctx.lib.entry[0].colours[0]==g_cfg.kbd.swatches[2]);
    CHECK(!memcmp(&g_cfg.kbd,&before,sizeof(before))&&refreshes==1&&writes==1&&wcsstr(statusText,L"Saved to"));
    wcscpy(inputName,L"Palette");ColourDialogStore(NULL,&ctx,LIB_SAVE_PALETTE);
    CHECK(ctx.selected==1&&ctx.lib.entry[1].count==8&&writes==2);
    ColourDialogStore(NULL,&ctx,LIB_SAVE_PALETTE);CHECK(writes==2&&wcsstr(statusText,L"already used"));
    ctx.selected=0;confirm=IDNO;ColourDialogStore(NULL,&ctx,LIB_UPDATE);CHECK(writes==2&&confirmCalls==1);
    confirm=IDYES;g_cfg.kbd.swatches[2]=RGB(10,20,30);wcscpy(inputName,L"Not an implicit rename");
    ColourDialogStore(NULL,&ctx,LIB_UPDATE);
    CHECK(writes==3&&ctx.lib.entry[0].colours[0]==RGB(10,20,30)&&!wcscmp(ctx.lib.entry[0].name,L"Swatch"));
    wcscpy(inputName,L"Renamed");ColourDialogStore(NULL,&ctx,LIB_RENAME);
    CHECK(writes==4&&!wcscmp(ctx.lib.entry[0].name,L"Renamed")&&ctx.lib.entry[0].colours[0]==RGB(10,20,30));
    confirm=IDNO;ColourDialogStore(NULL,&ctx,LIB_DELETE);CHECK(writes==4&&ctx.selected==0);
    confirm=IDYES;ColourDialogStore(NULL,&ctx,LIB_DELETE);
    CHECK(writes==5&&ctx.selected==-1&&!ctx.lib.entry[0].name[0]&&ctx.lib.entry[1].count==8);
    ctx.zone=1;wcscpy(inputName,L"Bar colour");ColourDialogStore(NULL,&ctx,LIB_SAVE_COLOUR);
    CHECK(ctx.lib.entry[0].count==1&&ctx.lib.entry[0].colours[0]==RGB(7,8,9));
    for(int zone=0;zone<2;zone++) for(int link=0;link<2;link++) {
        g_cfg.kbd=Group();g_cfg.bar=Group();g_cfg.kbd.effectIdx=11;g_cfg.bar.on=FALSE;
        g_cfg.kbd.white[0]=87;g_cfg.bar.brightness=72;ctx.zone=zone;g_cfg.link=link;
        GroupCfg keys=g_cfg.kbd,bar=g_cfg.bar;
        ctx.selected=0;CHECK(ColourDialogApply(&ctx,1));
        GroupCfg *source=zone?&bar:&keys,*peer=zone?&keys:&bar;
        source->swatches[1]=RGB(7,8,9);
        if(link) {peer->swatchCount=source->swatchCount;memcpy(peer->swatches,source->swatches,sizeof(peer->swatches));memcpy(peer->widths,source->widths,sizeof(peer->widths));}
        CHECK(!memcmp(&keys,&g_cfg.kbd,sizeof(keys))&&!memcmp(&bar,&g_cfg.bar,sizeof(bar)));
        ctx.selected=1;CHECK(ColourDialogApply(&ctx,1));
        const SavedColour *palette=&ctx.lib.entry[1];
        source->swatchCount=palette->count;memcpy(source->swatches,palette->colours,sizeof(source->swatches));memcpy(source->widths,palette->widths,sizeof(source->widths));
        if(link) {peer->swatchCount=source->swatchCount;memcpy(peer->swatches,source->swatches,sizeof(peer->swatches));memcpy(peer->widths,source->widths,sizeof(peer->widths));}
        CHECK(!memcmp(&keys,&g_cfg.kbd,sizeof(keys))&&!memcmp(&bar,&g_cfg.bar,sizeof(bar)));
    }
    ctx.selected=-1;CHECK(!ColourDialogApply(&ctx,0));ctx.selected=32;CHECK(!ColourDialogApply(&ctx,0));
}
static void UIFailures(void) {
    ColourDialog ctx;memset(&ctx,0,sizeof(ctx));ctx.selected=-1;ctx.readable=TRUE;
    g_cfg.kbd=Group();g_cfg.bar=Group();CHECK(LoadColourLibrary(&ctx.lib));
    for(int i=0;i<32;i++) {wchar_t name[48];swprintf(name,48,L"Slot %d",i);SavedColour e=Entry(name,0);int slot=-1;CHECK(StoreColourLibrary(&ctx.lib,&slot,&e)==LIBRARY_OK);}
    ColourLibrary before=ctx.lib;ctx.selected=8;wcscpy(inputName,L"Fresh");ColourDialogStore(NULL,&ctx,LIB_SAVE_PALETTE);
    CHECK(ctx.selected==8&&writes==32&&refreshes==0&&!memcmp(&ctx.lib,&before,sizeof(before))&&wcsstr(statusText,L"All 32"));
    char oldDisk[32769];strcpy(oldDisk,disk);writable=FALSE;chosenBand=1;ColourDialogStore(NULL,&ctx,LIB_UPDATE);
    CHECK(writes==33&&refreshes==0&&!strcmp(disk,oldDisk)&&!memcmp(&ctx.lib,&before,sizeof(before))&&wcsstr(statusText,L"Could not save"));
    writable=TRUE;readable=FALSE;ColourDialogStore(NULL,&ctx,LIB_DELETE);
    CHECK(writes==33&&ctx.selected==8&&refreshes==0&&wcsstr(statusText,L"Could not save"));
    readable=TRUE;wcscpy(inputName,L"  ");ColourDialogStore(NULL,&ctx,LIB_SAVE_COLOUR);
    CHECK(writes==33&&wcsstr(statusText,L"Enter a name"));
}
int main(int argc,char **argv) {
    CHECK(argc==2);scenario=argv[1];
    if(!strcmp(scenario,"roundtrip")) Roundtrip();else if(!strcmp(scenario,"bounds")) Bounds();
    else if(!strcmp(scenario,"failures")) Failures();else if(!strcmp(scenario,"names")) Names();
    else if(!strcmp(scenario,"full")) Full();else if(!strcmp(scenario,"concurrent")) Concurrent();
    else if(!strcmp(scenario,"apply")) Apply();else if(!strcmp(scenario,"ui-actions")) UIActions();
    else if(!strcmp(scenario,"ui-failures")) UIFailures();else CHECK(0);
    puts("Lighting colour library passed");return 0;
}
