/* Execute the production C# AliveMath after mechanical syntax adaptation.
   No camera, audio, processes, owner files or surrogate implementation. */
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const char *scenario;
#define CHECK(c) do { if (!(c)) { fprintf(stderr,"%s line %d: %s\n",scenario,__LINE__,#c);exit(1); } } while(0)
#include "lighting_alive_subject.h"
typedef struct {bool Computer,Playback,Microphone,Camera,AutoBrightness,CameraMirror;int Floor,Ceiling,Dark,Bright,BarFront;} AliveOptions;
typedef struct {bool Ready;double Position,Split,Blend,SleepDepth,SleepOffset,SleepBlend,SoundPulse,SoundRhythm,ComputerPressure;int Mode;} AliveAgent;
typedef struct {bool Enabled;double Master,Brightness;const char *Effect,*Name;
    int N;double Pos[12];bool Loop,Mirror;double Dir;AliveAgent Creature;
} Zone;
typedef struct {double Light,A,B,C,D,Stamp;} RoomSample;
typedef struct {RoomSample *Latest;} RoomCamera;
typedef struct {bool Ok,SignalFresh;float Level,Beat;} AudioCap;
typedef struct {bool OnAc;int Battery;float ComputerLoad,IdleSeconds;} SysInfo;
static AliveOptions Inputs;
static Zone Groups[2];
static int GroupCount=2,AliveMood;
static RoomCamera *Camera;
static AudioCap *Audio,*Microphone;
static SysInfo *Sys;
static double RoomFactor=1,roomTarget=1,roomLight,aliveEnergy=0.15,motionA,motionB,motionC,motionD,TestClock;
static double AliveActivity,AliveSound,AliveMovement;
static double brainLoad,brainBattery,brainA,brainB,brainC,brainD,brainIdle=60;
static AliveHearing hearing;
static double rawAliveSound,rawAliveBeat,aliveClock,aliveRemainder;
static bool aliveSoundFresh;
static int hearingMask;
#include "lighting_alive_tick_subject.h"
/* Observe real shader palette coordinates and linear fade weights, not an
   imitation shader. Actual nonlinear colour/output is replayed in C# too. */
static double TestGlow[12],TestPalette[12];
static int TestSamples;
static void GroupPal(Zone gr,double f,double *r,double *g,double *b) {
    (void)gr;TestPalette[TestSamples++]=f;*r=*g=*b=1;
}
static void Fade(double r,double g,double b,double w,double *rr,double *gg,double *bb) {
    (void)r;(void)g;(void)b;*rr=*gg=*bb=w;
}
static void SetZoneG(Zone gr,int slot,double r,double g,double b) {
    (void)gr;CHECK(r==g&&g==b);TestGlow[slot]=r;
}
#include "lighting_alive_glow_subject.h"
static Zone ShapeZone(int n) {
    Zone gr={.Enabled=true,.Master=0.565,.Brightness=0.77,.Effect="alive",.Name="kbd",.N=n,.Dir=1};
    for(int i=0;i<n;i++) gr.Pos[i]=n>1?i/(double)(n-1):0;
    return gr;
}
static void Render(Zone gr,double t) {TestSamples=0;RenderOrganic(gr,t);CHECK(TestSamples==gr.N);}
static double RenderAlive(double u,double t) {
    Zone gr=ShapeZone(1);gr.Pos[0]=u;Render(gr,t);return TestGlow[0];
}
static void Advance(int rate,double seconds) {
    int count=(int)ceil(rate*seconds);
    for(int i=0;i<count;i++) {
        double dt=fmin(1.0/rate,seconds-i/(double)rate);
        TestClock+=dt;
        if(Camera&&Camera->Latest) Camera->Latest->Stamp=TestClock;
        TickAndAudio(dt);
    }
}
static void TickFixture(void) {
    hearing.Reset();aliveClock=aliveRemainder=rawAliveSound=rawAliveBeat=0;aliveSoundFresh=false;hearingMask=0;
    Inputs=(AliveOptions){false,true,true,true,true,true,30,100,100,800,500};
    Groups[0]=ShapeZone(4);Groups[1]=ShapeZone(12);Groups[1].Brightness=0.23;Groups[1].Effect="gradient";
    RoomFactor=roomTarget=1;roomLight=motionA=motionB=motionC=motionD=0;aliveEnergy=0.15;TestClock=100;AliveMood=0;
    Camera=NULL;Audio=Microphone=NULL;Sys=NULL;AliveActivity=AliveSound=AliveMovement=0;
}

int main(int argc,char **argv) {
    CHECK(argc==2);scenario=argv[1];
    CHECK(ComputerLoad(0.2,0,0.8,0)==0.8);
    CHECK(HeadPosition(0.1,0.2)==0&&HeadPosition(0.9,0.2)==1&&HeadPosition(0.5,1)==0.5&&HeadPosition(NAN,0.2)==-1);
    CHECK(HeadFresh(0)&&HeadFresh(0.75)&&!HeadFresh(-0.0001)&&!HeadFresh(0.7501)&&!HeadFresh(NAN)&&!HeadFresh(INFINITY));
    if(!strcmp(scenario,"clock-front")) {
        CHECK(NightBias(23,23,7)==0&&NightBias(0,23,7)==1&&NightBias(6,23,7)==1&&NightBias(7,23,7)==0);
        CHECK(NightBias(12,23,7)==0&&NightBias(6.5,23,7)==0.5&&NightBias(23.5,23,7)==0.5);
        CHECK(NightBias(12,9,17)==1&&NightBias(8,9,17)==0&&NightBias(18,9,17)==0);
        CHECK(NightBias(NAN,23,7)==0&&NightBias(INFINITY,23,7)==0&&NightBias(-1,23,7)==0&&NightBias(24,23,7)==0);
        CHECK(NightBias(0,-1,7)==0&&NightBias(0,23,24)==0&&NightBias(0,7,7)==0);
        for(int front=1;front<1000;front+=37) for(int loop=0;loop<2;loop++) for(int i=0;i<1000;i++) {
            double u=i/1000.0,f=front/1000.0;
            double q=BarCoordinate(u,f,loop),v=BarPosition(q,f,loop);
            CHECK(q>=0&&q<=1&&fabs(v-u)<1e-12);
            CHECK(fabs(BarCoordinate(f,f,loop)-0.5)<1e-12);
        }
        CHECK(BarCoordinate(0,0,true)==0.5&&BarPosition(0.5,0,true)==0);
        CHECK(BarCoordinate(0,0,false)==0.5&&BarPosition(0.5,0,false)==0);
        CHECK(BarCoordinate(1,1,false)==0.5&&BarPosition(0.5,1,false)==1);
    } else if(!strcmp(scenario,"hearing-inputs")) {
        TickFixture();Inputs.Computer=Inputs.Camera=Inputs.AutoBrightness=false;
        AudioCap playback={true,true,0.3f,0.2f},mic={true,true,0.6f,0.7f};Audio=&playback;Microphone=&mic;
        Advance(60,1);CHECK(rawAliveSound>0.59&&rawAliveBeat>0.69&&AliveSound>0.8&&aliveSoundFresh);
        mic.SignalFresh=false;TickAndAudio(0);CHECK(rawAliveSound>0.29&&rawAliveSound<0.31&&rawAliveBeat>0.19&&rawAliveBeat<0.21);
        mic.SignalFresh=true;playback.SignalFresh=false;TickAndAudio(0);CHECK(rawAliveSound>0.59&&rawAliveBeat>0.69);
        playback.SignalFresh=true;playback.Level=playback.Beat=0;Inputs.Microphone=false;TickAndAudio(0);
        CHECK(hearing.Level==0&&hearing.Rhythm==0&&hearing.Startle==0&&AliveSound==0&&rawAliveSound==0);
        playback.SignalFresh=false;TickAndAudio(0);CHECK(!aliveSoundFresh&&hearing.Level==0);
    } else if(!strcmp(scenario,"brain-inputs")) {
        TickFixture();Inputs.Computer=true;
        SysInfo sys={false,10,0.9f,0};Sys=&sys;
        RoomSample sample={0.5,0.015,0.025,0.035,0.045,100};RoomCamera camera={&sample};Camera=&camera;
        AudioCap signal={true,true,0.08f};Audio=&signal;
        TickAndAudio(0.1);
        CHECK(brainLoad>0.89&&brainBattery==1&&brainA>0&&brainD>brainA&&rawAliveSound>0.07&&aliveSoundFresh&&AliveSound==0);
        Inputs.Computer=Inputs.Camera=Inputs.Playback=Inputs.Microphone=false;TickAndAudio(0.1);
        CHECK(brainLoad==0&&brainBattery==0&&brainA==0&&brainB==0&&brainC==0&&brainD==0);
        CHECK(AliveActivity==0&&AliveSound==0&&AliveMovement==0);
        Inputs.Computer=Inputs.Camera=Inputs.Playback=true;sample.Stamp=TestClock-3;signal.SignalFresh=false;TickAndAudio(0.1);
        CHECK(brainA==0&&brainD==0&&AliveSound==0&&brainLoad>0.89);
        sample.Stamp=TestClock+1;TickAndAudio(0.1);CHECK(brainA==0&&brainD==0);
        Inputs.AutoBrightness=true;Groups[0].Effect="static";TickAndAudio(0.1);
        CHECK(brainLoad==0&&brainBattery==0&&brainA==0&&brainD==0&&AliveSound==0);
        Groups[0].Effect="alive";Inputs.Computer=true;Inputs.Camera=true;sample.Stamp=TestClock;
        TickAndAudio(0.1);CHECK(brainLoad>0.89&&brainA>0);
        Groups[0].Master=0;Groups[1].Master=0;TickAndAudio(0.1);
        CHECK(brainLoad==0&&brainBattery==0&&brainA==0&&brainB==0&&brainC==0&&brainD==0);
    } else if(!strcmp(scenario,"room")) {
        CHECK(fabs(Room(0.1,100,800,30,100)-1.0)<1e-12);
        CHECK(fabs(Room(0.8,100,800,30,100)-0.3)<1e-12);
        CHECK(fabs(Room(0.45,100,800,30,100)-0.65)<1e-12);
        double last=2;
        for(int i=-100;i<=1100;i++) {
            double f=Room(i/1000.0,100,800,30,100);
            CHECK(f>=0.3-1e-12&&f<=1&&f<=last);last=f;
        }
        CHECK(Room(0.4,800,100,30,100)==1);
        CHECK(Room(0.4,100,120,30,100)==1);
        CHECK(Room(NAN,100,800,30,100)==1);
        CHECK(Room(INFINITY,100,800,30,100)==1);
        CHECK(fabs(Room(0,100,800,25,80)-0.8)<1e-12);
        CHECK(fabs(Room(1,100,800,25,80)-0.25)<1e-12);
        CHECK(Room(1,100,800,0,100)==0);
    } else if(!strcmp(scenario,"rates")) {
        const int rates[]={5,30,60,144,240};
        for(unsigned n=0;n<sizeof(rates)/sizeof(rates[0]);n++) {
            double factor=1,energy=0.15;
            for(int i=0;i<rates[n]*10;i++) {
                factor=Follow(factor,0.3,1.0/rates[n],5.0);
                energy=Follow(energy,0.9,1.0/rates[n],1.2);
            }
            CHECK(fabs(factor-(0.3+0.7*exp(-2)))<1e-12);
            CHECK(fabs(energy-(0.9-0.75*exp(-10/1.2)))<1e-12);
        }
        double a=1,b=1;
        for(int n=0;n<20;n++) {a=Follow(a,0.3,0.45,5);a=Follow(a,0.3,0.05,5);b=Follow(b,0.3,0.5,5);}
        CHECK(fabs(a-b)<1e-12);
    } else if(!strcmp(scenario,"spatial")) {
        CHECK(Spatial(0,1,0,0,0,false)==1);
        CHECK(Spatial(1,1,0,0,0,false)==0);
        CHECK(Spatial(0,1,0,0,0,true)==0);
        CHECK(Spatial(1,1,0,0,0,true)==1);
        CHECK(fabs(Spatial(0.5,0,0.25,0.75,1,false)-0.5)<1e-12);
        CHECK(Spatial(-10,1,0,0,0,false)==1);
        CHECK(Spatial(10,1,0,0,0,false)==0);
    } else if(!strcmp(scenario,"motion")) {
        CHECK(Motion(0.7,0.5,0.2)<1e-12);
        CHECK(Motion(0.1,0.4,-0.3)<1e-12);
        CHECK(Motion(0.51,0.5,0)==0);
        CHECK(Motion(0.9,0.1,0)==1);
        CHECK(Motion(0.1,0.9,0)==1);
        CHECK(CommonDelta(0.5,0,0,0)==0);
        CHECK(fabs(CommonDelta(0.2,0.2,0.2,0.2)-0.2)<1e-12);
        CHECK(fabs(CommonDelta(0.4,0.2,0.3,0.1)-0.25)<1e-12);
    } else if(!strcmp(scenario,"energy")) {
        double base=Energy(false,0,60,0,0,false);
        CHECK(base==0.15&&Energy(false,1,0,0,0,false)==base);
        CHECK(Energy(true,1,0,0,0,false)>Energy(true,0,60,0,0,false));
        CHECK(Energy(false,0,60,1,0,false)>base);
        CHECK(Energy(false,0,60,0,1,false)>base);
        CHECK(Energy(true,1,0,1,1,false)==1);
        CHECK(Energy(true,1,0,1,1,true)==0.75);
        CHECK(Energy(false,1,0,0,0,true)==base);
    } else if(!strcmp(scenario,"stale")) {
        CHECK(Fresh(0)&&Fresh(2)&&!Fresh(2.001)&&!Fresh(-0.01)&&!Fresh(NAN)&&!Fresh(INFINITY));
        CHECK(Follow(0.6,0,0,5)==0.6&&Follow(0.6,0,-1,5)==0.6);
        CHECK(Follow(0.6,0,2,5)==0.6&&Follow(0.6,0,NAN,5)==0.6);
        CHECK(Follow(0.6,0,INFINITY,5)==0.6);
        CHECK(Unit(NAN)==0&&Unit(INFINITY)==0&&Unit(-1)==0&&Unit(2)==1);
    } else if(!strcmp(scenario,"tick")) {
        const int rates[]={5,60,144,240};
        for(unsigned nrate=0;nrate<sizeof(rates)/sizeof(rates[0]);nrate++) {
            int rate=rates[nrate];
            TickFixture();RoomSample sample={0.8,1,0,0,0,100};RoomCamera camera={&sample};
            AudioCap playback={true,true,0.6f},mic={true,true,0.4f};Camera=&camera;Audio=&playback;Microphone=&mic;
            for(int n=0;n<rate*10;n++) {TestClock+=1.0/rate;sample.Stamp=TestClock;TickAndAudio(1.0/rate);}
            CHECK(fabs(RoomFactor-(0.3+0.7*exp(-2)))<1e-12&&AliveMood==3);
            CHECK(fabs(motionA-(1-exp(-10/0.12)))<1e-12&&motionB==0);
            CHECK(Groups[0].Master==0.565&&Groups[1].Master==0.565&&Groups[0].Brightness==0.77&&Groups[1].Brightness==0.23);
            double before=RoomFactor;sample.Stamp=TestClock-3;playback.SignalFresh=mic.SignalFresh=false;TickAndAudio(0.1);
            CHECK(RoomFactor>before&&AliveMood==0&&AliveSound==0&&AliveMovement==0);
            before=RoomFactor;sample.Stamp=TestClock+10;TickAndAudio(0.1);CHECK(RoomFactor>before&&AliveMovement==0);
            Inputs.Camera=false;TickAndAudio(0.1);CHECK(RoomFactor==1);
            Inputs.Camera=true;Camera=NULL;TickAndAudio(0.1);CHECK(RoomFactor==1);
            Camera=&camera;sample.Stamp=TestClock;Groups[0].Master=Groups[1].Master=0;TickAndAudio(0.1);CHECK(RoomFactor==1&&AliveMood==0);
            Groups[0].Master=0.565;Groups[0].Effect="static";Inputs.AutoBrightness=false;TickAndAudio(0.1);CHECK(RoomFactor==1&&AliveMood==0);
            Inputs.AutoBrightness=true;TickAndAudio(0.1);CHECK(RoomFactor<1); /* independent of Alive */
            Inputs.AutoBrightness=false;TickAndAudio(0.1);CHECK(RoomFactor==1); /* exact manual path */
        }
        TickFixture();Inputs.AutoBrightness=Inputs.Camera=Inputs.Playback=Inputs.Microphone=false;
        RoomSample sample={0.8,1,0,0,0,100};RoomCamera camera={&sample};Camera=&camera;
        AudioCap signal={true,true,0.9f};Audio=Microphone=&signal;
        TickAndAudio(0.1);CHECK(AliveMood==0&&motionA==0&&RoomFactor==1);
        Inputs.Microphone=true;signal.SignalFresh=false;TickAndAudio(0.1);CHECK(AliveMood==0);
        signal.SignalFresh=true;TickAndAudio(0.5);CHECK(AliveMood==3);
        Microphone=NULL;TickAndAudio(0.1);CHECK(AliveMood==0);
        Inputs.Microphone=false;Inputs.Playback=true;TickAndAudio(0.5);CHECK(AliveMood==3);
        Inputs.Playback=false;Inputs.Camera=true;TickAndAudio(0.1);CHECK(motionA>0);
    } else if(!strcmp(scenario,"response-computer")) {
        const int rates[]={5,60,144,240};
        for(unsigned n=0;n<sizeof(rates)/sizeof(rates[0]);n++) {
            TickFixture();Inputs=(AliveOptions){true,false,false,false,false,true,30,100,100,800,500};
            SysInfo sys={true,80,0.1f,60};Sys=&sys;int rate=rates[n];
            Advance(rate,10);double rest=RenderGlow(aliveEnergy,0,0);
            sys.IdleSeconds=0.15f;Advance(rate,0.4);double active=RenderGlow(aliveEnergy,0,0);
            printf("computer %d Hz resting %.6f -> active %.6f (%.3fx)\n",rate,rest,active,active/rest);
            CHECK(active/rest>1.30); /* held activity must stand out within 400ms */
            sys.IdleSeconds=5;Advance(rate,4);CHECK(RenderGlow(aliveEnergy,0,0)/rest<1.10);
            sys.ComputerLoad=1;Advance(rate,0.4);CHECK(RenderGlow(aliveEnergy,0,0)/rest>1.15);
            CHECK(Groups[0].Master==0.565&&Groups[1].Brightness==0.23&&RoomFactor==1);
        }
    } else if(!strcmp(scenario,"response-sound")) {
        const int rates[]={5,60,144,240};
        for(unsigned n=0;n<sizeof(rates)/sizeof(rates[0]);n++) {
            TickFixture();Inputs=(AliveOptions){false,false,true,false,false,true,30,100,100,800,500};
            AudioCap mic={true,true,0};Microphone=&mic;int rate=rates[n];Advance(rate,10);
            double rest=RenderGlow(aliveEnergy,0,0);mic.Level=0.6f;Advance(rate,0.3);Advance(rate,0.4);
            double active=RenderGlow(aliveEnergy,0,0);
            printf("sound %d Hz quiet %.6f -> meaningful %.6f (%.3fx)\n",rate,rest,active,active/rest);
            CHECK(active/rest>1.25&&AliveSound>0.5&&AliveActivity==0&&AliveMovement==0); /* qualified meaningful sound, 300ms gate + original 400ms response */
            mic.SignalFresh=false;Advance(rate,4);CHECK(RenderGlow(aliveEnergy,0,0)/rest<1.10&&AliveSound==0);
            CHECK(mic.Level==0.6f&&RoomFactor==1); /* never change shared music analysis */
        }
    } else if(!strcmp(scenario,"response-movement")) {
        const int rates[]={5,60,144,240};
        for(unsigned n=0;n<sizeof(rates)/sizeof(rates[0]);n++) {
            TickFixture();Inputs=(AliveOptions){false,false,false,true,false,false,30,100,100,800,500};
            RoomSample sample={0.5,0,0,0,0,100};RoomCamera camera={&sample};Camera=&camera;
            int rate=rates[n];Advance(rate,10);double rest=RenderAlive(0,0),restRight=RenderAlive(1,0);
            sample.A=0.02;Advance(rate,0.4);
            double left=RenderAlive(0,0),right=RenderAlive(1,0);
            printf("movement %d Hz left %.6f right %.6f (%.3fx local)\n",rate,left,right,left/right);
            CHECK(left/rest>1.35&&(left/rest)/(right/restRight)>1.30&&AliveMovement>0.4&&AliveSound==0&&AliveActivity==0);
            Inputs.CameraMirror=true;CHECK(fabs(RenderAlive(1,0)/restRight-left/rest)<1e-12);
            CHECK(RoomFactor==1&&Groups[0].Master==0.565);
        }
    } else if(!strcmp(scenario,"response-envelope")) {
        double attack=React(0.15,1,0.2),release=React(1,0.15,0.2);
        CHECK(attack>0.70&&attack<0.96); /* prompt but never an instantaneous flash */
        CHECK(release>0.75&&release<0.90); /* soft tail, not a hard edge or sticky plateau */
        CHECK(React(0.5,1,0)==0.5&&React(0.5,1,2)==0.5);
        CHECK(Sound(0)==0&&Sound(0.01)==0&&Sound(NAN)==0&&Sound(INFINITY)==0);
        CHECK(Movement(0)==0&&Movement(0.002)==0&&Movement(NAN)==0&&Movement(INFINITY)==0);
        CHECK(Sound(0.08)>0.5&&Sound(10)==1&&Movement(0.02)>0.4&&Movement(10)==1);
        double maximumRest=RenderGlow(0.175,1,0),minimumRest=RenderGlow(0.175,-1,0);
        CHECK(maximumRest/minimumRest<1.25);
        double active=React(0.175,Energy(true,0.1,0.15,0,0,false),0.4);
        CHECK(RenderGlow(active,-1,0)/maximumRest>1.30); /* signal beats the bed's opposing phase */
        for(int e=-10;e<=110;e++) for(int w=-10;w<=10;w++) for(int m=0;m<=10;m++) {
            double glow=RenderGlow(e/100.0,w/10.0,m/10.0);CHECK(glow>=0&&glow<=1);
        }
        const int rates[]={5,60,144,240};double upRef=-1,downRef=-1;
        for(unsigned n=0;n<sizeof(rates)/sizeof(rates[0]);n++) {
            TickFixture();Inputs=(AliveOptions){true,false,false,false,false,true,30,100,100,800,500};
            SysInfo sys={true,80,0.1f,60};Sys=&sys;Advance(rates[n],10);
            sys.IdleSeconds=0.15f;Advance(rates[n],0.4);double up=RenderAlive(0,0);
            CHECK(AliveActivity>0.5&&AliveSound==0&&AliveMovement==0);
            sys.IdleSeconds=5;Advance(rates[n],0.4);double down=RenderAlive(0,0);
            if(n==0) {upRef=up;downRef=down;}
            CHECK(fabs(up-upRef)<1e-10&&fabs(down-downRef)<1e-10);
            Inputs.Computer=false;TickAndAudio(0.1);CHECK(AliveActivity==0);
            Groups[0].Effect="gradient";TickAndAudio(0.1);
            CHECK(AliveActivity==0&&AliveSound==0&&AliveMovement==0&&aliveEnergy==0.15);
        }
    } else if(!strcmp(scenario,"organic-motion")) {
        TickFixture();Inputs=(AliveOptions){.CameraMirror=true};Advance(60,10);
        CHECK(aliveEnergy==0.15&&AliveActivity==0&&AliveSound==0&&AliveMovement==0);
        Zone gr=ShapeZone(4);double lo[4]={2,2,2,2},hi[4]={0},firstPalette=0,lastPalette=0;
        int visited=0,spatialFrames=0,gathered[2]={0},split[2]={0};
        for(int frame=0;frame<=240;frame++) {
            double t=frame/5.0;Render(gr,t);int lead=0;double low=2,high=0;
            for(int i=0;i<4;i++) {
                lo[i]=fmin(lo[i],TestGlow[i]);hi[i]=fmax(hi[i],TestGlow[i]);
                if(TestGlow[i]>TestGlow[lead]) lead=i;
                low=fmin(low,TestGlow[i]);high=fmax(high,TestGlow[i]);
                CHECK(TestGlow[i]>0.20&&TestGlow[i]<0.56); /* lit bed, not strobe/blackout */
            }
            visited|=1<<lead;if(high-low>0.12) spatialFrames++;
            if(frame==0) firstPalette=TestPalette[0];
            lastPalette=TestPalette[0];
            // Dense geometry checks do not invent physical keys: render above
            // is still ONLY four coarse zones, even with a one-colour palette.
            for(int loop=0;loop<2;loop++) {
                Zone shape=gr;shape.Loop=loop;double body[101];int peaks[101],count=0;
                for(int i=0;i<=100;i++) {body[i]=AliveBody(shape,i/100.0,t);CHECK(body[i]>=0&&body[i]<=1);}
                for(int i=0;i<=100;i++) {
                    double left=i>0?body[i-1]:(loop?body[99]:-1);
                    double right=i<100?body[i+1]:(loop?body[1]:-1);
                    if(body[i]>0.60&&body[i]>left&&body[i]>=right) peaks[count++]=i;
                }
                if(count==1) gathered[loop]++;
                for(int a=0;a<count;a++) for(int b=a+1;b<count;b++) {
                    double valley=1;for(int i=peaks[a];i<=peaks[b];i++) valley=fmin(valley,body[i]);
                    if(peaks[b]-peaks[a]>25&&valley<0.80*fmin(body[peaks[a]],body[peaks[b]])) split[loop]++;
                }
            }
        }
        for(int i=0;i<4;i++) CHECK(hi[i]/lo[i]>1.65); /* old tiny sine cannot pass */
        CHECK(visited==15&&spatialFrames>180&&firstPalette-lastPalette>4.5);
        CHECK(gathered[0]>10&&split[0]>10&&gathered[1]>10&&split[1]>10);
        printf("organic four-zone leads=%x, spatial=%d/241, gather=%d/%d split=%d/%d, palette travel=%.3f\n",
               visited,spatialFrames,gathered[0],gathered[1],split[0],split[1],firstPalette-lastPalette);
    } else if(!strcmp(scenario,"organic-geometry")) {
        TickFixture();Inputs=(AliveOptions){.CameraMirror=true};Zone gr=ShapeZone(12);
        for(int loop=0;loop<2;loop++) for(int frame=-600;frame<=600;frame++) {
            gr.Loop=loop;gr.Mirror=false;gr.Dir=1;double t=frame/5.0,normal[12],palette[12];
            Render(gr,-t);memcpy(normal,TestGlow,sizeof(normal));memcpy(palette,TestPalette,sizeof(palette));
            gr.Dir=-1;Render(gr,t);
            for(int i=0;i<12;i++) CHECK(fabs(TestGlow[i]-normal[i])<1e-12&&fabs(TestPalette[i]-palette[i])<1e-12);
            gr.Dir=1;Render(gr,t);
            if(loop) CHECK(fabs(TestGlow[0]-TestGlow[11])<1e-12&&fabs(TestPalette[11]-TestPalette[0]-1)<1e-12);
            gr.Mirror=true;Render(gr,t);
            for(int i=0;i<6;i++) CHECK(fabs(TestGlow[i]-TestGlow[11-i])<1e-12&&fabs(TestPalette[i]-TestPalette[11-i])<1e-12);
        }
        double maxStep=0,maxPaletteStep=0;
        for(int loop=0;loop<2;loop++) {
            gr=ShapeZone(12);gr.Loop=loop;Render(gr,0);double before[12],palBefore[12];
            memcpy(before,TestGlow,sizeof(before));memcpy(palBefore,TestPalette,sizeof(palBefore));
            for(int frame=1;frame<=240*24;frame++) {
                Render(gr,frame/240.0);
                for(int i=0;i<12;i++) {
                    double step=fabs(TestGlow[i]-before[i]),palStep=fabs(TestPalette[i]-palBefore[i]);
                    maxStep=fmax(maxStep,step);maxPaletteStep=fmax(maxPaletteStep,palStep);
                    CHECK(step<0.009&&palStep<0.007); /* no seam/cusp/pop; no frame RNG */
                }
                memcpy(before,TestGlow,sizeof(before));memcpy(palBefore,TestPalette,sizeof(palBefore));
            }
        }
        printf("organic continuous 240/s maxima: linear-weight %.6f, palette %.6f\n",maxStep,maxPaletteStep);
    } else if(!strcmp(scenario,"organic-shape")) {
        // At an equal gather/split phase one cycle later, translating a rigid
        // pair leaves its ring integral unchanged. Breathing widths must not.
        Zone gr=ShapeZone(12);gr.Loop=true;int reshaped=0;double largest=0;
        for(int frame=0;frame<96;frame++) {
            double t=frame*0.5,area=0,nextArea=0;
            for(int i=0;i<512;i++) {
                area+=AliveBody(gr,i/512.0,t)/512;
                nextArea+=AliveBody(gr,i/512.0,t+2*3.14159265358979323846/0.47)/512;
            }
            double change=fabs(nextArea-area);largest=fmax(largest,change);if(change>0.025) reshaped++;
        }
        CHECK(reshaped>30);printf("organic non-rigid cycles: %d/96, maximum area change %.6f\n",reshaped,largest);
    } else if(!strcmp(scenario,"organic-response")) {
        // Retain the original strong response thresholds at EVERY body phase,
        // not just wherever the moving pool happens to be brightest at t=0.
        TickFixture();Inputs=(AliveOptions){.CameraMirror=false};Zone gr=ShapeZone(4);
        for(int source=0;source<3;source++) for(int loop=0;loop<2;loop++) for(int frame=-50;frame<=240;frame++) {
            double t=frame/5.0,rest=source==0?0.175:0.15,quiet[4];gr.Loop=loop;
            aliveEnergy=rest;motionA=0;Render(gr,t);memcpy(quiet,TestGlow,sizeof(quiet));
            double sound=source==1?Sound(0.08):0,movement=source==2?Movement(0.02):0;
            aliveEnergy=React(rest,Energy(source==0,0.1,0.15,sound,movement,false),0.4);
            motionA=source==2?React(0,movement,0.4):0;Render(gr,t);
            if(source<2) for(int i=0;i<4;i++) CHECK(TestGlow[i]/quiet[i]>(source==0?1.30:1.25));
            else CHECK(TestGlow[0]/quiet[0]>1.35&&(TestGlow[0]/quiet[0])/(TestGlow[3]/quiet[3])>1.30);
            for(int i=0;i<4;i++) CHECK(TestGlow[i]>=0&&TestGlow[i]<=1);
        }
    } else if(!strcmp(scenario,"demand")) {
        for(int flags=0;flags<128;flags++) {
            bool session=flags&1,lit=flags&2,alive=flags&4,camera=flags&8,automatic=flags&16,mic=flags&32,playback=flags&64;
            int result=Demand(session,lit,alive,camera,automatic,mic,playback);
            CHECK((result&1)==(session&&lit&&camera&&(alive||automatic)?1:0));
            CHECK((result&2)==(session&&lit&&alive&&mic?2:0));
            CHECK((result&4)==(session&&lit&&alive&&playback?4:0));
        }
    } else CHECK(false);
    printf("Lighting Alive %s passed\n",scenario);return 0;
}
