/* Production Loop control flow with virtual time/render/HID only. No devices,
   threads, real waits or duplicate scheduler/backoff implementation. */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr,"%s line %d: %s\n",scenario,__LINE__,#c); exit(1); } } while (0)
#define FREQ 1000000L
static const char *scenario;
static bool running, DeviceLost, ExclusiveLock, WantExclusiveLock;
static int Fps, RequestedFps, DeviceFpsCap, WriteUs, LateFrames, LockRetries, overrun;
static int changeAt,changeTo,repeatAt,deviceCap=250,frameRate[10000];
static double Speed, nextLockTry, lockTryGap;
static long ticks, frameTicks[10000];
static double frameTime[10000], frameDt[10000];
static int frames, frameLimit, workload, begins, ends, wakes;
static struct {bool Computer;} Inputs;
static int Sys=1,AliveKeysMode=-1,AliveBarMode=-1,activityCalls;
static long activityAt[10000];
static void PollActivity(void) {activityAt[activityCalls++]=ticks;}
static double Min(double a,double b) { return a<b?a:b; }
int Max(int a,int b) { return a>b?a:b; }
static void ClockStart(void) { ticks=0; }
static long ClockTicks(void) { return ticks; }
static void SleepMs(int ms) { ticks+=(long)ms*1000; }
static void Spin(int count) { (void)count; ticks++; }
static void timeBeginPeriod(int n) { CHECK(n==1); begins++; }
static void timeEndPeriod(int n) { CHECK(n==1); ends++; }
static bool Reopen(void) { DeviceLost=false; return true; }
static bool TryExclusiveUpgrade(void) { ExclusiveLock=true; return true; }
static void ReAssert(bool force) { if(force) wakes++; }
static void Frame(double t,double dt) {
    CHECK(frames<10000);frameTicks[frames]=ticks;frameTime[frames]=t;frameDt[frames]=dt;frameRate[frames]=Fps;frames++;
    if(workload==3 && frames%120==0) ticks+=18000; /* cheap HID, late CPU */
}
static void Push(void) {
    WriteUs=2000;
    if(workload==1 && frames%60==0) WriteUs=20000; /* isolated expensive miss */
    if((workload==2 || workload==3) && frames%120!=0) WriteUs=100000;
    if(workload==4) WriteUs=150000; /* sustained device capacity limit */
    if(workload==5 && frames<=120) WriteUs=100000;
    if(workload==6 && frames==20) ticks+=450000;
    if(workload==7 && frames==20) ticks+=2000000;
    ticks+=WriteUs;
}
static void PublishFrame(void) {
    if(frames==changeAt || (repeatAt && frames%repeatAt==0)) RequestedFps=changeTo;
    if(frames>=frameLimit) running=false;
}
#include "lighting_cadence_subject.h"
static void Run(int work,int count,int fps,double speed) {
    running=true;DeviceLost=false;ExclusiveLock=WantExclusiveLock=true;
    Fps=RequestedFps=fps;DeviceFpsCap=deviceCap;Speed=speed;WriteUs=LateFrames=LockRetries=overrun=0;
    nextLockTry=lockTryGap=3.0;frames=begins=ends=wakes=0;frameLimit=count;workload=work;
    Loop();
    CHECK(frames==count && begins==1 && ends==1 && wakes==(work==7?1:0));
}
int main(int argc,char **argv) {
    CHECK(argc==2);scenario=argv[1];
    if(!strcmp(scenario,"speed")) {
        double speeds[]={0.0,0.25,0.5,1.0,2.0};
        for(int s=0;s<5;s++) {
            Run(0,360,60,speeds[s]);CHECK(Fps==60 && LateFrames==0);
            for(int i=0;i<frames;i++) {
                CHECK(frameTicks[i]==i*(FREQ/60));CHECK(frameDt[i]>=0);
            }
        }
    } else if(!strcmp(scenario,"wall-clock")) {
        double speeds[]={0.0,0.25,0.5,1.0,2.0};
        for(int s=0;s<5;s++) {
            Run(0,360,60,speeds[s]);
            for(int i=0;i<frames;i++) CHECK(fabs(frameTime[i]-frameTicks[i]/(double)FREQ)<1e-10);
        }
    } else if(!strcmp(scenario,"isolated")) {
        Run(1,7800,60,0.5);CHECK(Fps==60 && overrun==1 && LateFrames==130);
    } else if(!strcmp(scenario,"recovered")) {
        Run(2,120,60,0.5);CHECK(Fps==60 && overrun==0 && LateFrames==119);
    } else if(!strcmp(scenario,"cheap-late")) {
        Run(3,240,60,0.5);CHECK(Fps==60 && overrun==0 && LateFrames==240);
    } else if(!strcmp(scenario,"sustained")) {
        Run(4,119,60,0.5);CHECK(Fps==60 && overrun==119);
        Run(4,120,60,0.5);CHECK(Fps==48 && overrun==0);
        Run(5,132,60,0.5);CHECK(Fps==48 && overrun==0);
        for(int i=121;i<frames;i++) CHECK(frameTicks[i]-frameTicks[i-1]==FREQ/48);
    } else if(!strcmp(scenario,"floor")) {
        Run(4,1000,60,0.5);CHECK(Fps==15);
        Run(4,120,17,0.5);CHECK(Fps==15);
        Run(4,1000,10,0.5);CHECK(Fps==10); /* a lower device cap is never raised */
    } else if(!strcmp(scenario,"rates")) {
        int rates[]={5,15,30,60,144,240};
        double speeds[]={0.1,0.5,1.0,5.0};
        for(unsigned r=0;r<sizeof(rates)/sizeof(rates[0]);r++) for(unsigned s=0;s<4;s++) {
            Run(0,120,rates[r],speeds[s]);CHECK(Fps==rates[r]);
            for(int i=1;i<frames;i++) CHECK(frameTicks[i]-frameTicks[i-1]==FREQ/rates[r]);
        }
    } else if(!strcmp(scenario,"live-rate")) {
        int rates[]={144,5,240,30};
        for(unsigned r=0;r<4;r++) {
            changeAt=60;changeTo=rates[r];Run(0,130,60,0.5);CHECK(Fps==rates[r]);
            for(int i=0;i<frames;i++) CHECK(frameRate[i]==(i<60?60:rates[r]));
            for(int i=61;i<frames;i++) CHECK(frameTicks[i]-frameTicks[i-1]==FREQ/rates[r]);
            for(int i=1;i<frames;i++) CHECK(fabs(frameDt[i]-(frameTicks[i]-frameTicks[i-1])/(double)FREQ)<1e-10);
        }
    } else if(!strcmp(scenario,"device-cap")) {
        for(deviceCap=7;deviceCap<=100;deviceCap+=31) {
            changeAt=60;changeTo=240;Run(0,130,144,0.5);CHECK(Fps==deviceCap);
            for(int i=0;i<frames;i++) CHECK(frameRate[i]==deviceCap);
        }
        deviceCap=40;changeTo=5;Run(0,130,144,0.5);CHECK(Fps==5);
    } else if(!strcmp(scenario,"repeat-request")) {
        repeatAt=1;changeTo=60;Run(5,240,60,0.5);CHECK(Fps==48&&overrun==0);
        for(int i=121;i<frames;i++) CHECK(frameTicks[i]-frameTicks[i-1]==FREQ/48);
    } else if(!strcmp(scenario,"missed-dt")) {
        Run(6,100,60,0.5);CHECK(frameDt[20]>0.45&&frameDt[20]<0.5);
        CHECK(fabs(frameDt[20]-(frameTicks[20]-frameTicks[19])/(double)FREQ)<1e-10);
        Run(7,100,60,0.5);CHECK(frameDt[20]==0.0&&frameDt[21]>0.0);
    } else if(!strcmp(scenario,"activity")) {
        for(int reason=0;reason<5;reason++) {
            Inputs.Computer=reason!=0;Sys=reason!=1;
            AliveKeysMode=reason>=3?0:-1;AliveBarMode=reason==4?1:-1;
            activityCalls=0;Run(0,240,240,0.1);
            if(reason<3) CHECK(activityCalls==0);
            else {
                CHECK(activityCalls>=18&&activityCalls<=20);
                for(int i=1;i<activityCalls;i++) CHECK(activityAt[i]-activityAt[i-1]>=50000&&activityAt[i]-activityAt[i-1]<55000);
            }
        }
    } else if(!strcmp(scenario,"new-budget")) {
        changeAt=119;changeTo=144;Run(4,120,60,0.5);CHECK(Fps==144&&overrun==1);
        deviceCap=10;changeAt=120;changeTo=240;Run(4,140,60,0.5);CHECK(Fps==10);
    } else CHECK(false);
    printf("Lighting cadence %s passed\n",scenario);return 0;
}
