/* Actual embedded C# UseDither/Dither/Push, mechanically adapted by the Python
   test. Only allocation, clock, pacing and HID I/O are substituted. No devices. */
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <errno.h>
#include <time.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
typedef unsigned char byte;
static const char *scenario;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s line %d: %s\n", scenario, __LINE__, #c); exit(1); } } while (0)
static int LampCount, Slots, ReportLen, nbatch, DitherMode, MaxR, MaxG, MaxB;
static int OffR, OffG, OffB, OffFlags, ReportPaceUs, WriteUs, WriteUsMax, WriteFails, failRun;
static bool Interleaved, DeviceLost;
static void *h;
static byte control[51], *CtrlOff=control;
static pthread_mutex_t hidLock=PTHREAD_MUTEX_INITIALIZER, ioLock=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t ioChanged=PTHREAD_COND_INITIALIZER;
static bool pauseFirst, firstEntered, allowFrame, controlAttempted, controlDone;
static int controlKind;
/* cleanup models C# Monitor's finally, including early returns. */
pthread_mutex_t *LockHid(void) { CHECK(!pthread_mutex_lock(&hidLock));return &hidLock; }
void UnlockHid(pthread_mutex_t **guard) { CHECK(!pthread_mutex_unlock(*guard)); }
#define HID_GUARD pthread_mutex_t *guard __attribute__((cleanup(UnlockHid)))=LockHid()
static double Fr[16], Fg[16], Fb[16], Er[16], Eg[16], Eb[16];
static double *fr=Fr, *fg=Fg, *fb=Fb, *er=Er, *eg=Eg, *eb=Eb;
static double *frPrev, *fgPrev, *fbPrev;
static double previewR[16],previewG[16],previewB[16];
static int shownR[16],shownG[16],shownB[16];
static const char *hexPairs="0123456789abcdef";
static double Now, targetsAt;
static bool lampDitherTrace[16];
static int Pr[16], Pg[16], Pb[16], *pr=Pr, *pg=Pg, *pb=Pb, *nr, *ng, *nb2;
static byte reports[2][51], sent[2][51], *bufs[2]={reports[0],reports[1]};
static int writes, failAt, events[8], eventCount;
static int Min(int a,int b) { return a<b?a:b; }
static double Max(double a,double b) { return a>b?a:b; }
static int *AllocInts(int n) { int *p=calloc((size_t)n,sizeof(*p)); CHECK(p); return p; }
static double *AllocDoubles(int n) { double *p=calloc((size_t)n,sizeof(*p)); CHECK(p); return p; }
static long Timestamp(void) { static long tick; return tick+=100; }
static bool HidD_SetFeature(void *handle,byte *b,int len) {
    (void)handle; CHECK(len==ReportLen);CHECK(!pthread_mutex_lock(&ioLock));CHECK(eventCount<8);
    int bi=b==bufs[0]?0:(b==bufs[1]?1:-1);
    events[eventCount++]=bi>=0?bi+1:(b==CtrlOff?4:3);writes++;
    if(bi>=0) memcpy(sent[bi],b,(size_t)len);
    bool ok=writes!=failAt;
    if(pauseFirst && bi==0) {
        firstEntered=true;CHECK(!pthread_cond_broadcast(&ioChanged));
        while(!allowFrame) CHECK(!pthread_cond_wait(&ioChanged,&ioLock));
    }
    CHECK(!pthread_mutex_unlock(&ioLock));return ok;
}
static void Pace(int us) {
    CHECK(!pthread_mutex_lock(&ioLock));CHECK(eventCount<8);events[eventCount++]=-us;
    CHECK(!pthread_mutex_unlock(&ioLock));
}
#include "lighting_colour_subject.h"
static void ClearIO(int fail) { writes=eventCount=0; failAt=fail; memset(sent,0,sizeof(sent)); }
static void Fixture(int mode,int scale,bool interleaved) {
    free(nr);free(ng);free(nb2);free(frPrev);free(fgPrev);free(fbPrev);
    nr=ng=nb2=NULL;frPrev=fgPrev=fbPrev=NULL;
    Now=0.0;targetsAt=-1.0;memset(lampDitherTrace,0,sizeof(lampDitherTrace));
    LampCount=16;Slots=8;ReportLen=51;nbatch=2;DitherMode=mode;MaxR=MaxG=MaxB=scale;
    Interleaved=interleaved;OffFlags=1;OffR=19;OffG=interleaved?20:27;OffB=interleaved?21:35;
    ReportPaceUs=1000;WriteUs=WriteUsMax=WriteFails=failRun=0;DeviceLost=false;
    memset(reports,0,sizeof(reports));memset(Fr,0,sizeof(Fr));memset(Fg,0,sizeof(Fg));memset(Fb,0,sizeof(Fb));
    for(int i=0;i<LampCount;i++) {
        pr[i]=pg[i]=pb[i]=-1;
        previewR[i]=previewG[i]=previewB[i]=0;shownR[i]=shownG[i]=shownB[i]=0;
        er[i]=fmod(i*0.6180339887498949,1.0)-0.5;
        eg[i]=fmod(i*0.6180339887498949+0.3333,1.0)-0.5;
        eb[i]=fmod(i*0.6180339887498949+0.6667,1.0)-0.5;
    }
    h=(void*)1;pauseFirst=firstEntered=allowFrame=controlAttempted=controlDone=false;
    ClearIO(0);
}
static void Fill(double r,double g,double b) {
    for(int i=0;i<LampCount;i++) { fr[i]=r;fg[i]=g;fb[i]=b; }
}
static int RoundCode(double v,int scale) { return (int)(v*scale/255.0+0.5); }
static void CheckRounded(void) {
    for(int i=0;i<LampCount;i++) {
        CHECK(pr[i]==RoundCode(fr[i],MaxR) && pg[i]==RoundCode(fg[i],MaxG) && pb[i]==RoundCode(fb[i],MaxB));
        CHECK(er[i]==0.0 && eg[i]==0.0 && eb[i]==0.0);
    }
}
static void TestSteady(void) {
    for(int coarse=0;coarse<2;coarse++) for(int layout=0;layout<2;layout++)
    for(int neutral=0;neutral<2;neutral++) for(int down=0;down<2;down++) {
        Fixture(0,coarse?63:255,layout!=0);
        int previous=down?255:0;
        for(int frame=0;frame<120;frame++) {
            double v=down?20.0-frame*0.1:8.1+frame*0.1;
            Fill(v,neutral?v:v*0.4,neutral?v:v*0.15);
            ClearIO(0);Push(false);CheckRounded();
            CHECK(down?pr[0]<=previous:pr[0]>=previous);previous=pr[0];
        }
    }
}
static void TestModes(void) {
    for(int coarse=0;coarse<2;coarse++) for(int mode=-1;mode<=1;mode++) {
        Fixture(mode,coarse?63:255,false);
        bool enabled=mode==1 || (mode==-1 && coarse), differs=false;
        CHECK(UseDither()==enabled);
        for(int frame=0;frame<180;frame++) {
            Fill(8.1+frame*0.08,3.1+frame*0.06,1.3+frame*0.05);
            ClearIO(0);Push(false);
            if(!enabled) CheckRounded();
            for(int i=0;i<LampCount;i++) {
                if(pr[i]!=RoundCode(fr[i],MaxR) || pg[i]!=RoundCode(fg[i],MaxG) || pb[i]!=RoundCode(fb[i],MaxB)) differs=true;
            }
        }
        CHECK(differs==enabled);
        /* Switching Steady on clears a carry immediately, not one frame later. */
        DitherMode=0;Fill(8.35,3.25,1.15);ClearIO(0);Push(false);CheckRounded();
    }
    Fixture(-1,255,false);MaxG=63;CHECK(UseDither());MaxG=255;MaxB=63;CHECK(UseDither());
}
static void TestHeldBlack(void) {
    Fixture(1,255,false);Fill(8.35,3.25,1.15);Push(false);
    ClearIO(0);Push(false);CheckRounded();
    ClearIO(0);Push(false);CHECK(writes==0);
    for(int i=0;i<LampCount;i++) er[i]=eg[i]=eb[i]=0.8;
    Fill(0.0004,0.0004,0.0004);ClearIO(0);Push(false);CheckRounded();
    ClearIO(0);Push(false);CHECK(writes==0);
    ClearIO(0);Push(true);CHECK(writes==2);
}
static void TestNeutral(void) {
    for(int mixed=0;mixed<3;mixed++) {
        Fixture(1,mixed==1?63:255,false);
        if(mixed==2) { MaxG=127;MaxB=63; }
        for(int frame=0;frame<80;frame++) {
            double code=8.1+frame*0.1;
            Fill(code*255.0/MaxR,code*255.0/MaxG,code*255.0/MaxB);
            ClearIO(0);Push(false);
            for(int i=0;i<LampCount;i++) {
                CHECK(pr[i]==pg[i] && pg[i]==pb[i]);
                CHECK(er[i]==eg[i] && eg[i]==eb[i]);
                CHECK(pr[i]>=floor(code) && pr[i]<=ceil(code));
            }
        }
    }
}
static void TestRetry(void) {
    Fixture(0,255,false);Fill(20.2,5,2);ClearIO(2);Push(false);
    CHECK(writes==2 && WriteFails==1 && failRun==1 && !DeviceLost);
    for(int i=0;i<LampCount;i++) CHECK(pr[i]==-1 && pg[i]==-1 && pb[i]==-1);
    ClearIO(0);Push(false);CHECK(writes==2 && failRun==0);CheckRounded();
    ClearIO(0);Push(false);CHECK(writes==0);
    Fill(40.2,10,6);
    for(int frame=0;frame<8;frame++) {
        ClearIO(1);Push(false);CHECK(writes==2);
        for(int i=0;i<LampCount;i++) CHECK(pr[i]==20 && pg[i]==5 && pb[i]==2);
    }
    CHECK(DeviceLost && failRun==0 && WriteFails==9);
    ClearIO(0);Push(false);CHECK(writes==2);CheckRounded();
}
static void TestLayout(void) {
    for(int layout=0;layout<2;layout++) for(int partial=0;partial<2;partial++) {
        Fixture(0,255,layout!=0);if(partial) LampCount=11;
        for(int i=0;i<LampCount;i++) { fr[i]=20+i;fg[i]=50+i;fb[i]=80+i; }
        Push(true);CHECK(writes==2 && eventCount==3);
        CHECK(events[0]==1 && events[1]==-1000 && events[2]==2);
        CHECK(sent[0][OffFlags]==0 && sent[1][OffFlags]==1);
        for(int i=0;i<LampCount;i++) {
            int bi=i/Slots,s=i%Slots,st=layout?s*4:s;
            CHECK(sent[bi][OffR+st]==pr[i] && sent[bi][OffG+st]==pg[i] && sent[bi][OffB+st]==pb[i]);
        }
        ReportPaceUs=0;ClearIO(0);Push(true);CHECK(eventCount==2 && writes==2);
        LampCount=4;nbatch=1;ReportPaceUs=1000;ClearIO(0);Push(true);
        CHECK(eventCount==1 && writes==1 && sent[0][OffFlags]==1);
    }
}
static void TestNoWriteCost(void) {
    Fixture(0,255,false);Fill(20.2,5,2);Push(false);WriteUs=20000;
    ClearIO(0);Push(false);CHECK(writes==0 && WriteUs==0);
}
static void *RenderWorker(void *unused) { (void)unused;Push(true);return NULL; }
static void *ControlWorker(void *unused) {
    (void)unused;CHECK(!pthread_mutex_lock(&ioLock));controlAttempted=true;
    CHECK(!pthread_cond_broadcast(&ioChanged));CHECK(!pthread_mutex_unlock(&ioLock));
    if(controlKind==0) CHECK(PinGate(3));else ReAssert(controlKind==2);
    CHECK(!pthread_mutex_lock(&ioLock));controlDone=true;
    CHECK(!pthread_cond_broadcast(&ioChanged));CHECK(!pthread_mutex_unlock(&ioLock));return NULL;
}
static void TestTransaction(void) {
    for(int kind=0;kind<3;kind++) {
        Fixture(0,255,false);Fill(20.2,5,2);controlKind=kind;pauseFirst=true;
        pthread_t render,maintenance;CHECK(!pthread_create(&render,NULL,RenderWorker,NULL));
        CHECK(!pthread_mutex_lock(&ioLock));
        while(!firstEntered) CHECK(!pthread_cond_wait(&ioChanged,&ioLock));
        CHECK(!pthread_mutex_unlock(&ioLock));
        CHECK(!pthread_create(&maintenance,NULL,ControlWorker,NULL));
        CHECK(!pthread_mutex_lock(&ioLock));
        while(!controlAttempted) CHECK(!pthread_cond_wait(&ioChanged,&ioLock));
        /* Give a broken caller time to enter while the first report is held.
           Correct callers wait on hidLock until COMPLETE and cache promotion. */
        struct timespec deadline;CHECK(!clock_gettime(CLOCK_REALTIME,&deadline));
        deadline.tv_nsec+=200000000L;
        if(deadline.tv_nsec>=1000000000L) { deadline.tv_sec++;deadline.tv_nsec-=1000000000L; }
        while(!controlDone) {
            int status=pthread_cond_timedwait(&ioChanged,&ioLock,&deadline);
            if(status==ETIMEDOUT) break;
            CHECK(!status);
        }
        allowFrame=true;CHECK(!pthread_cond_broadcast(&ioChanged));CHECK(!pthread_mutex_unlock(&ioLock));
        CHECK(!pthread_join(render,NULL));CHECK(!pthread_join(maintenance,NULL));pauseFirst=false;
        CHECK(writes==3 && eventCount==4);
        CHECK(events[0]==1 && events[1]==-1000 && events[2]==2 && events[3]==(kind==0?3:4));
        if(kind==2) {
            for(int i=0;i<LampCount;i++) CHECK(pr[i]==-1 && pg[i]==-1 && pb[i]==-1);
            ClearIO(0);Push(false);CHECK(writes==2); /* force invalidation was not lost */
        } else CheckRounded();
        /* Early returns release the monitor too. */
        ClearIO(0);Push(false);CHECK(writes==0);CHECK(PinGate(3));
        h=NULL;CHECK(!PinGate(3));ReAssert(true);h=(void*)1;CHECK(PinGate(3));
    }
}
/* The same physical signal at different sample rates, not a larger colour
   delta simply because the test loops more often. Units are source bytes/s. */
static void TestRateMotion(void) {
    const int rates[]={5,30,60,144,240};
    const double speeds[]={0.0,1.5,2.9,3.1,6.0,30.0};
    for(int mode=-1;mode<=1;mode++) for(int coarse=0;coarse<2;coarse++)
    for(unsigned rate=0;rate<sizeof(rates)/sizeof(rates[0]);rate++)
    for(unsigned speed=0;speed<sizeof(speeds)/sizeof(speeds[0]);speed++) for(int direction=-1;direction<=1;direction+=2) {
        Fixture(mode,coarse?63:255,false);
        bool wanted=(mode==1||(mode==-1&&coarse))&&speeds[speed]>3.0;
        int n=rates[rate]*2;double sumError=0,start=direction<0?80.1:8.1;
        Fill(start,start*0.4,start*0.15);Push(false);
        for(int frame=1;frame<=n;frame++) {
            Now=frame/(double)rates[rate];double r=start+direction*speeds[speed]*Now;
            Fill(r,r*0.4,r*0.15);ClearIO(0);Push(false);
            for(int i=0;i<LampCount;i++) CHECK(lampDitherTrace[i]==wanted);
            if(!wanted) CheckRounded();
            sumError+=pr[0]-r*MaxR/255.0;
        }
        if(wanted) CHECK(fabs(sumError)<2.001); /* feedback conserves code mean */
    }
}
static void TestRateJitter(void) {
    const double steps[]={1.0/60,1.0/144,1.0/240,0.002,0.009,0.05,0.2,0.4};
    for(int coarse=0;coarse<2;coarse++) {
        Fixture(1,coarse?63:255,false);Fill(8.1,3.24,1.215);Push(false);
        for(int frame=0;frame<800;frame++) {
            Now+=steps[frame%8];double r=8.1+3.6*fmod(Now,8.0);
            Fill(r,r*0.4,r*0.15);ClearIO(0);Push(false);
            for(int i=0;i<LampCount;i++) CHECK(lampDitherTrace[i]);
        }
    }
}
static void TestRateChoices(void) {
    const int rates[]={5,60,144,240};
    for(int mode=-1;mode<=1;mode++) for(int coarse=0;coarse<2;coarse++)
    for(unsigned rate=0;rate<sizeof(rates)/sizeof(rates[0]);rate++) {
        Fixture(mode,coarse?63:255,false);
        for(int frame=0;frame<rates[rate];frame++) {
            Now=frame/(double)rates[rate];double r=8.1+30.0*Now;
            Fill(r,r,r);ClearIO(0);Push(false);
            for(int i=0;i<LampCount;i++) CHECK(pr[i]==pg[i]&&pg[i]==pb[i]);
            if(mode==0||(mode==-1&&!coarse)) CheckRounded();
        }
        Now+=1.0/rates[rate];ClearIO(0);Push(false);CheckRounded();
        Now+=1.0/rates[rate];ClearIO(0);Push(false);CHECK(writes==0);
        Fill(0.0004,0.0004,0.0004);Now+=1.0/rates[rate];ClearIO(0);Push(false);CheckRounded();
        for(int i=0;i<LampCount;i++) CHECK(!lampDitherTrace[i]);
        Now+=1.0/rates[rate];ClearIO(0);Push(false);CHECK(writes==0);
    }
}
static void TestRateClock(void) {
    /* Rounding can leave many samples without a HID write. The motion clock
       belongs to samples, so those skips cannot stretch the motion interval. */
    Fixture(0,255,false);Fill(8,3,1);Push(false);DitherMode=1;
    for(int frame=1;frame<=4;frame++) {
        Now=frame/240.0;Fill(8+6*Now,3,1);ClearIO(0);Push(false);
        CHECK(writes==0);
        for(int i=0;i<LampCount;i++) CHECK(lampDitherTrace[i]);
    }
    /* Direct/legacy Push calls with no advancing sample stamp retain their
       former 60 Hz sensitivity; a clock reset/gap never divides by zero. */
    double times[]={Now,-1.0,0.0,4.0};
    for(int frame=0;frame<4;frame++) {
        Now=times[frame];Fill(9+frame*0.1,3,1);ClearIO(0);Push(false);
        for(int i=0;i<LampCount;i++) CHECK(lampDitherTrace[i]);
    }
    Fill(9.31,3,1);ClearIO(0);Push(false);CheckRounded();
    for(int i=0;i<LampCount;i++) CHECK(!lampDitherTrace[i]);
}
static void CheckPreview(const char *expected) {
    byte bytes[16*6+2];memset(bytes,0xcc,sizeof(bytes));int w=1;
    WritePreviewColours(bytes,&w);CHECK(w==1+LampCount*6&&bytes[0]==0xcc&&bytes[w]==0xcc);
    for(int i=0;i<LampCount;i++) CHECK(!memcmp(bytes+1+i*6,expected,6));
}
static void TestPreviewTransaction(void) {
    for(int mode=-1;mode<=1;mode++) for(int scale=63;scale<=255;scale+=192) {
        Fixture(mode,scale,false);MaxG=127;MaxB=255;
        for(int i=0;i<LampCount;i++) {previewR[i]=255;previewG[i]=255;previewB[i]=255;}
        Fill(255,0,127.5);ClearIO(2);Push(false);CheckPreview("000000");
        ClearIO(0);Push(false);CheckPreview("ffffff");CHECK(writes==2);
        Fill(0,0,0);for(int i=0;i<LampCount;i++) {previewR[i]=12.4;previewG[i]=80.5;previewB[i]=250.2;}
        ClearIO(1);Push(false);CheckPreview("ffffff"); // partial packet cannot claim new intent
        ClearIO(0);Push(false);CheckPreview("0c51fa");
        // Same wire codes behind zero RGB gains: intent must still advance.
        for(int i=0;i<LampCount;i++) {previewR[i]=255;previewG[i]=120;previewB[i]=0;}
        ClearIO(0);Push(false);CHECK(writes==0);CheckPreview("ff7800");
        for(int i=0;i<LampCount;i++) {previewR[i]=0;previewG[i]=0;previewB[i]=0;}
        ClearIO(0);Push(false);CheckPreview("000000");
        CHECK(PreviewByte(NAN)==0&&PreviewByte(-INFINITY)==0&&PreviewByte(INFINITY)==255);
        CHECK(PreviewByte(-1)==0&&PreviewByte(256)==255&&PreviewByte(127.5)==128);
        for(int i=0;i<LampCount;i++) {previewR[i]=3+i;previewG[i]=50+i;previewB[i]=150+i;}
        ClearIO(0);Push(false);CHECK(writes==0);
        byte encoded[16*6];int w=0;WritePreviewColours(encoded,&w);CHECK(w==16*6);
        for(int i=0;i<LampCount;i++) {
            char expected[32];int length=snprintf(expected,sizeof(expected),"%02x%02x%02x",3+i,50+i,150+i);CHECK(length==6);
            CHECK(!memcmp(encoded+i*6,expected,6));
        }
    }
}
int main(int argc,char **argv) {
    CHECK(argc==2);scenario=argv[1];
    if(!strcmp(scenario,"preview-transaction")) TestPreviewTransaction();
    else if(!strcmp(scenario,"steady")) TestSteady();
    else if(!strcmp(scenario,"modes")) TestModes();
    else if(!strcmp(scenario,"held-black")) TestHeldBlack();
    else if(!strcmp(scenario,"neutral")) TestNeutral();
    else if(!strcmp(scenario,"retry")) TestRetry();
    else if(!strcmp(scenario,"layout")) TestLayout();
    else if(!strcmp(scenario,"no-write-cost")) TestNoWriteCost();
    else if(!strcmp(scenario,"transaction")) TestTransaction();
    else if(!strcmp(scenario,"rate-motion")) TestRateMotion();
    else if(!strcmp(scenario,"rate-jitter")) TestRateJitter();
    else if(!strcmp(scenario,"rate-choices")) TestRateChoices();
    else if(!strcmp(scenario,"rate-clock")) TestRateClock();
    else CHECK(false);
    free(nr);free(ng);free(nb2);free(frPrev);free(fgPrev);free(fbPrev);
    printf("Lighting colour %s passed\n",scenario);return 0;
}
