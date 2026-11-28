/* Production LampReportLayout, mechanically adapted from embedded C# by Python.
   Probe offsets are synthetic, not measured on an attached HID device. */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct LampReportLayout {
    int Slots, OffCount, OffFlags, OffId, OffR, OffG, OffB, OffI;
    bool Interleaved;
} LampReportLayout;
static const char *scenario;
#define CHECK(c) do { if (!(c)) { fprintf(stderr,"%s line %d: %s\n",scenario,__LINE__,#c);exit(1); } } while(0)
static LampReportLayout *allocated[4096];
static int allocatedCount;
static LampReportLayout *NewLayout(void) {
    CHECK(allocatedCount<4096);
    LampReportLayout *p=calloc(1,sizeof(*p));CHECK(p);allocated[allocatedCount++]=p;return p;
}
static int Min(int a,int b) { return a<b?a:b; }
static int Max(int a,int b) { return a>b?a:b; }
#include "lighting_report_subject.h"
static void Expect(LampReportLayout *r,int slots,bool interleaved,int id,int red) {
    CHECK(r && r->Slots==slots && r->Interleaved==interleaved);
    CHECK(r->OffCount==1 && r->OffFlags==2 && r->OffId==id && r->OffR==red);
    CHECK(r->OffG==red+(interleaved?1:slots));
    CHECK(r->OffB==red+(interleaved?2:slots*2));
    CHECK(r->OffI==red+(interleaved?3:slots*3));
}
static void TestInterleaved(void) {
    const int lengths[]={51,64,128};
    for(int len=0;len<3;len++) for(int idLast=0;idLast<2;idLast++) for(int rgbLast=0;rgbLast<2;rgbLast++) {
        int id=3+idLast*14,red=19+rgbLast*28;
        Expect(Resolve(lengths[len],8,1,2,id,red,red+1,red+2,red+3),8,true,3,19);
    }
    /* These first-instance inputs caused the old resolver to rewind below
       zero, then label planar fallback offsets as interleaved. */
    Expect(Resolve(51,0,1,2,3,19,20,21,22),8,true,3,19);
    Expect(Resolve(64,0,1,2,3,19,20,21,22),8,true,3,19);
}
static void TestPlanar(void) {
    const int counts[]={1,3,8};
    for(int c=0;c<3;c++) for(int idLast=0;idLast<2;idLast++) for(int rgbLast=0;rgbLast<2;rgbLast++) {
        int n=counts[c],red=3+n*2,r=red+rgbLast*(n-1),id=3+idLast*(n-1)*2;
        LampReportLayout *layout=Resolve(3+n*6+13,n,1,2,id,r,r+n,r+n*2,r+n*3);
        Expect(layout,n,n==1,3,red);
    }
}
static void TestReject(void) {
    CHECK(!Resolve(8,8,1,2,3,19,20,21,22));
    CHECK(!Resolve(51,8,1,1,3,19,20,21,22));
    CHECK(!Resolve(51,8,1,1,2,18,19,20,21));
    CHECK(!Resolve(51,8,0,2,3,19,20,21,22));
    CHECK(!Resolve(51,8,1,2,-1,19,20,21,22));
    CHECK(!Resolve(51,8,1,2,3,-1,20,21,22));
    CHECK(!Resolve(51,8,1,2,3,19,21,20,22));
    CHECK(!Resolve(51,8,1,2,3,19,20,21,23));
    CHECK(!Resolve(51,8,1,2,4,19,20,21,22));
    CHECK(!Resolve(64,8,1,2,4,20,21,22,23));
    CHECK(!Resolve(52,8,3,4,5,21,22,23,24));
    CHECK(!Resolve(52,8,3,4,5,21,29,37,45));
    CHECK(!Resolve(51,8,1,2,3,20,21,22,23));
    CHECK(!Resolve(51,8,1,2,3,19,27,35,44));
    CHECK(!Resolve(51,8,19,2,3,19,20,21,22));
    CHECK(!Resolve(65536,8,1,2,3,19,20,21,22));
    CHECK(!Resolve(51,256,1,2,3,19,20,21,22));
    /* Descriptor capacity cannot override contradictory/missing probes. */
    CHECK(!Resolve(51,8,1,2,3,0,0,0,0));
}
static void TestCapacity(void) {
    /* FeatureReportByteLength is the maximum over reports and can include
       padding. Neither it nor per-usage ReportCount=1 is an update-slot count. */
    Expect(Resolve(64,8,1,2,3,19,20,21,22),8,true,3,19);
    Expect(Resolve(64,0,1,2,3,19,20,21,22),8,true,3,19);
    Expect(Resolve(128,0,1,2,17,47,48,49,50),8,true,3,19);
    Expect(Resolve(64,0,1,2,3,19,27,35,43),8,false,3,19);
    CHECK(!Resolve(51,-1,1,2,3,19,20,21,22));
    CHECK(!Resolve(51,7,1,2,3,19,20,21,22));
    CHECK(!Resolve(51,9,1,2,3,19,20,21,22));
    /* The same probe can be first of four slots or last of two when padded. */
    CHECK(!Resolve(27,0,1,2,3,11,12,13,14));
    Expect(Resolve(27,4,1,2,3,11,12,13,14),4,true,3,11);
    Expect(Resolve(27,2,1,2,3,11,12,13,14),2,true,3,7);
    for(int i=0;i<8;i++) {
        LampReportLayout *r=Resolve(64,8,1,2,3,19,20,21,22);
        CHECK(r->OffId+i*2+1<r->OffR);
        CHECK(r->OffI+i*4<51); /* actual report, not padded transport length */
    }
}
int main(int argc,char **argv) {
    CHECK(argc==2);scenario=argv[1];
    if(!strcmp(scenario,"interleaved")) TestInterleaved();
    else if(!strcmp(scenario,"planar")) TestPlanar();
    else if(!strcmp(scenario,"reject")) TestReject();
    else if(!strcmp(scenario,"capacity")) TestCapacity();
    else CHECK(false);
    for(int i=0;i<allocatedCount;i++) free(allocated[i]);
    printf("Lighting report %s passed\n",scenario);return 0;
}
