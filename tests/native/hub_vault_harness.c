/* Production portable formats and transaction coordinator; synthetic data only.
   No Windows desktop, owner profile, network or hardware access. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#include <math.h>
typedef int BOOL;
typedef uint32_t COLORREF;
#define TRUE 1
#define FALSE 0
#define ZeroMemory(p,n) memset(p,0,n)
#define RGB(r,g,b) ((COLORREF)((r)|((g)<<8)|((b)<<16)))
#define GetRValue(c) ((c)&255)
#define GetGValue(c) (((c)>>8)&255)
#define GetBValue(c) (((c)>>16)&255)
static int _wcsicmp(const wchar_t *a,const wchar_t *b) {
    while(*a && *b && towlower((wint_t)*a)==towlower((wint_t)*b)) {a++;b++;}
    return (int)towlower((wint_t)*a)-(int)towlower((wint_t)*b);
}
#define PRISM_COLOUR_FORMAT_ONLY
#include "colour_library_store.h"
#include "vault_protocol.h"
#include "vault_transaction.h"
static const char *scenario;
#define CHECK(x) do {if(!(x)){fprintf(stderr,"Vault %s line %d: %s\n",scenario,__LINE__,#x);exit(1);}} while(0)
static void settings_test(void) {
    char text[96]; HvSettings parsed;
    for (int h=0;h<3;h++) for (int b=0;b<2;b++) for(int s=0;s<2;s++) {
        HvSettings input={h,b,s};CHECK(HvFormatSettings(&input,text,sizeof(text)));
        CHECK(HvParseSettings(text,strlen(text),&parsed));
        CHECK(parsed.hold==h&&parsed.balance==b&&parsed.smooth==s);
    }
    HvSettings input={0,0,0};CHECK(HvFormatSettings(&input,text,sizeof(text)));
    char canonical[96];strcpy(canonical,text);
    for(size_t n=0;n<strlen(text);n++) CHECK(!HvParseSettings(text,n,&parsed));
    for(size_t i=0;i<strlen(canonical);i++) {
        strcpy(text,canonical);text[i]='!';memset(&parsed,0x55,sizeof(parsed));HvSettings before=parsed;
        CHECK(!HvParseSettings(text,strlen(text),&parsed));CHECK(!memcmp(&before,&parsed,sizeof(parsed)));
    }
    strcpy(text,canonical);text[13]='3';CHECK(!HvParseSettings(text,strlen(text),&parsed));
    strcpy(text,canonical);text[23]='2';CHECK(!HvParseSettings(text,strlen(text),&parsed));
    strcpy(text,canonical);text[32]='2';CHECK(!HvParseSettings(text,strlen(text),&parsed));
    strcpy(text,canonical);text[8]=0;CHECK(!HvParseSettings(text,strlen(canonical),&parsed));
    strcpy(text,canonical);strcat(text,"Camera=1\n");CHECK(!HvParseSettings(text,strlen(text),&parsed));
    strcpy(text,canonical);text[6]='2';CHECK(!HvParseSettings(text,strlen(text),&parsed));
    /* Length must be checked BEFORE copying into the fixed canonical buffer. */
    char huge[8192];memset(huge,'x',sizeof(huge));memcpy(huge,canonical,strlen(canonical));huge[sizeof(huge)-1]=0;
    CHECK(!HvParseSettings(huge,sizeof(huge)-1,&parsed));
    input.hold=-1;CHECK(!HvFormatSettings(&input,text,sizeof(text)));
    input.hold=0;input.balance=2;CHECK(!HvFormatSettings(&input,text,sizeof(text)));
    input.balance=0;input.smooth=-1;CHECK(!HvFormatSettings(&input,text,sizeof(text)));
    input.smooth=0;CHECK(!HvFormatSettings(&input,text,8));
}
static void protocol_test(void) {
    char key[80]="v_",pair[13],id[33];memset(key+2,'a',64);key[66]=0;CHECK(HvKey(key));
    key[0]='d';CHECK(!HvKey(key));key[0]='v';key[4]='G';CHECK(!HvKey(key));key[4]='a';strcat(key,"x");CHECK(!HvKey(key));
    CHECK(HvReady("HVS1\nready\n",pair)==1);CHECK(HvReady("HVS1\npair ABCDEF012345\n",pair)==2);CHECK(!strcmp(pair,"ABCDEF012345"));
    const char *bad[]={"HVS1\nready\nx","HVS1\npair ABCDEF01234Z\n","HVS1\npair abcdef012345\n","HVS2\nready\n","ready","HVS1\npair ABC\n"};
    for(size_t i=0;i<sizeof(bad)/sizeof(*bad);i++)CHECK(!HvReady(bad[i],pair));
    CHECK(HvSaved("HVI1\naaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n",id));CHECK(HvHexId(id,32));
    CHECK(!HvSaved("HVI1\naaaaaaaaaaaaaaaaaaaaaaaaaaaaaaag\n",id));
    CHECK(!HvSaved("HVI1\naaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\nx",id));
    HvVersion history[HV_VERSIONS];int count=99;CHECK(HvHistory("HVL1\n",history,&count)&&count==0);
    char text[8000]="HVL1\n";
    for(int i=0;i<64;i++) {char line[80];snprintf(line,sizeof(line),"%032x\t2026-11-16T12:30:59Z\t%c\n",i,i%2?'s':'c');strcat(text,line);}
    CHECK(HvHistory(text,history,&count)&&count==64);CHECK(history[0].kind==HV_COLOURS&&history[1].kind==HV_SETTINGS);
    CHECK(!strcmp(history[63].id,"0000000000000000000000000000003f"));
    strcat(text,"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\t2026-11-16T12:30:59Z\ts\n");CHECK(!HvHistory(text,history,&count));
    const char *broken[]={"HVL2\n","HVL1\na\n","HVL1\naaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\t2026-11-16T12:30:59Z\tx\n",
        "HVL1\naaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\t2026-11-16T12:30:59Z\ts\ntrailing",
        "HVL1\naaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\t2026-11-16T12:30:59Z\ts\naaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\t2026-11-16T12:30:59Z\ts\n"};
    for(size_t i=0;i<sizeof(broken)/sizeof(*broken);i++)CHECK(!HvHistory(broken[i],history,&count));
}
static SavedColour colour(const wchar_t *name,int value) {
    SavedColour e;memset(&e,0,sizeof(e));wcscpy(e.name,name);e.count=2;e.colours[0]=RGB(value,1,2);e.colours[1]=RGB(250,255,0);e.widths[0]=0.25;e.widths[1]=4;return e;
}
static void colours_test(void) {
    ColourLibrary local,incoming,out,before;memset(&local,0,sizeof(local));memset(&incoming,0,sizeof(incoming));
    local.entry[4]=colour(L"Original",20);incoming.entry[0]=colour(L"NEW \u00e9",70);incoming.entry[20]=local.entry[4];
    int added=-1;CHECK(HvMergeColours(&local,&incoming,&out,&added)&&added==1);
    CHECK(!wcscmp(out.entry[0].name,L"NEW \u00e9")&&!memcmp(&out.entry[4],&local.entry[4],sizeof(SavedColour)));
    char *text=FormatColourLibrary(&out);CHECK(text);ColourLibrary parsed;CHECK(ParseColourLibrary(text,strlen(text),&parsed));CHECK(!memcmp(&out,&parsed,sizeof(out)));
    text[12]^=1;CHECK(!ParseColourLibrary(text,strlen(text),&parsed));free(text);
    CHECK(HvMergeColours(&out,&incoming,&parsed,&added)&&added==0);
    before=out;incoming.entry[20].widths[0]=0.5;CHECK(!HvMergeColours(&local,&incoming,&out,&added));CHECK(!memcmp(&before,&out,sizeof(out)));
    incoming.entry[20]=local.entry[4];wcscpy(incoming.entry[20].name,L"oRIGINAL");CHECK(HvMergeColours(&local,&incoming,&out,&added));
    incoming.entry[20].colours[0]++;CHECK(!HvMergeColours(&local,&incoming,&out,&added));
    memset(&local,0,sizeof(local));
    for(int i=0;i<32;i++){wchar_t name[48];swprintf(name,48,L"Occupied%d",i);local.entry[i]=colour(name,i);}
    CHECK(!HvMergeColours(&local,&incoming,&out,&added));
    memset(&local,0,sizeof(local)); /* isolate validation from the capacity guard */
    memset(&incoming,0,sizeof(incoming));incoming.entry[0]=colour(L"Bad",0);incoming.entry[0].widths[0]=NAN;
    CHECK(!HvMergeColours(&local,&incoming,&out,&added));
}
typedef struct { int disk[3],before[3],after[3],calls,failWrite,failUndo,conflictCall,editOnFailure,writes; } Disk;
static int same(void *ctx,int index,int updated) {
    Disk *d=ctx;d->calls++;if(d->calls==d->conflictCall)d->disk[index]=99;
    return d->disk[index]==(updated?d->after[index]:d->before[index]);
}
static int write(void *ctx,int index,int updated) {
    Disk *d=ctx;d->writes++;
    if(updated&&index==d->failWrite){if(d->editOnFailure)d->disk[0]=99;return 0;}
    if(!updated&&index==d->failUndo)return 0;
    d->disk[index]=updated?d->after[index]:d->before[index];return 1;
}
static Disk disk(void){Disk d={{1,2,3},{1,2,3},{4,5,6},0,-1,-1,-1,0,0};return d;}
static void transaction_test(void) {
    Disk d=disk();CHECK(HvCommit(&d,3,same,write)==HV_APPLIED);CHECK(d.disk[0]==4&&d.disk[1]==5&&d.disk[2]==6);
    for(int i=0;i<3;i++){d=disk();d.failWrite=i;CHECK(HvCommit(&d,3,same,write)==HV_IO);CHECK(!memcmp(d.disk,d.before,sizeof(d.disk)));}
    d=disk();d.disk[2]=9;CHECK(HvCommit(&d,3,same,write)==HV_CONFLICT);CHECK(d.disk[0]==1&&d.disk[1]==2&&d.disk[2]==9&&d.writes==0);
    d=disk();d.conflictCall=5;CHECK(HvCommit(&d,3,same,write)==HV_CONFLICT);CHECK(d.disk[0]==1&&d.disk[1]==99&&d.disk[2]==3);
    d=disk();d.failWrite=2;d.failUndo=0;CHECK(HvCommit(&d,3,same,write)==HV_PARTIAL);CHECK(d.disk[0]==4&&d.disk[1]==2);
    d=disk();d.failWrite=2;d.editOnFailure=1;CHECK(HvCommit(&d,3,same,write)==HV_PARTIAL);CHECK(d.disk[0]==99&&d.disk[1]==2);
}
int main(int argc,char **argv) {
    if(argc!=2)return 2;scenario=argv[1];
    if(!strcmp(scenario,"settings"))settings_test();
    else if(!strcmp(scenario,"protocol"))protocol_test();
    else if(!strcmp(scenario,"colours"))colours_test();
    else if(!strcmp(scenario,"transaction"))transaction_test();
    else return 2;
    printf("PASS vault %s\n",scenario);return 0;
}
