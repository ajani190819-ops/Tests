/* Actual embedded C# policy/agent, mechanically adapted to C++ syntax only.
   No Python surrogate, devices, training, file I/O, native APIs or owner data. */
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
static const char *scenario;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr,"%s line %d: %s\n",scenario,__LINE__,#c);std::exit(1); } } while(0)
#include "lighting_alive_policy_subject.h"
#include "lighting_alive_gpu_shim.h"
// Actual production per-group control block and Alive shader with recording
// palette/Fade/output; only the adjacent full-frame UI/fade work is excluded.
struct Positions {
    double value[12]={};bool absent=false;
    double &operator[](int i) {return value[i];}
    double operator[](int i) const {return value[i];}
    Positions &operator=(const double *p) {absent=p==nullptr;if(p) std::copy(p,p+12,value);return *this;}
    bool operator==(std::nullptr_t) const {return absent;}
};
struct Zone {
    bool Enabled=true,Loop=false,Mirror=false,Reverse=false,Equalise=true,SoftBlend=true;
    double Master=0.565,Brightness=0.77,Speed=1,Phase=0;
    const void *Balance=nullptr; // opaque immutable device snapshot at this seam
    const char *Effect="alive",*Name="kbd";int N=4;Positions Pos;
    double *PosAcross=nullptr,*PosLoop=nullptr;int *Idx=nullptr;
    int *PalR=nullptr,*PalG=nullptr,*PalB=nullptr;
    double *PalW=nullptr,*plR=nullptr,*plG=nullptr,*plB=nullptr,*palGain=nullptr;
    double *oldR=nullptr,*oldG=nullptr,*oldB=nullptr,*oldGain=nullptr,*oldW=nullptr;
    int oldCount=0;double XfadeLeft=0,XfadeTotal=0;
    AliveAgent Creature;
    double Direction() const {return Reverse?-1.0:1.0;}
};
struct ZoneList {
    int Length=2;Zone *item[2]={};
    Zone *&operator[](int i) {return item[i];}
};
static ZoneList Groups,aliveViews;
static AliveAgent sharedAlive,faceFollow;
static bool faceTracked=false,HeadPaused=false;
static AliveHearing hearing;
static Zone *aliveSource=nullptr;
static int aliveSourceIndex=-1;
static double aliveClock=0,aliveRemainder=0,rawAliveSound=0,rawAliveBeat=0,brainIdle=60;
static bool aliveSoundFresh=false;
static double TestSound=0,TestBeat=0;
static void PrepPaletteG(Zone *gr) {static double prepared=1;gr->plR=&prepared;}
static struct {bool CameraMirror=false,Computer=true,Playback=true,Microphone=false,Camera=true,Clock=true,HeadTracking=false;int NightStart=23,NightEnd=7,BarFront=500;} Inputs;
static struct {double LocalHour=-1;} TestSys;
static auto Sys=&TestSys;
static int OverlayMode=0;
static double AliveActivity=0,AliveSound=0,AliveMovement=0,brainLoad=0,brainBattery=0,brainA=0,brainB=0,brainC=0,brainD=0;
static double AliveHeadX=-1,AliveHeadY=0,AliveHeadW=0.2,AliveHeadH=0;
static int AliveHeadState=0,AliveHeadCount=0,AliveHeadAge=1000;
static double aliveEnergy=0.15,roomLight=0,motionA=0,motionB=0,motionC=0,motionD=0;
static int AliveKeysMode=-1,AliveBarMode=-1,AliveMood=0;
static bool FixedStep=false;
static double NominalDt=1.0/60;
static double TestGlow[12],TestPalette[12],LastPalette,GroupGlow[2][12],GroupPalette[2][12];
static double TestColour[3]={1,1,1},LastColour[3],TestRGB[12][3];
static const char *RenderedEffect[2];static int *RenderedPalette[2];
static double RenderedTime[2],RenderedMaster[2],RenderedBrightness[2];
static const void *RenderedBalance[2];
static bool RenderedLoop[2],RenderedReverse[2],RenderedMirror[2];
static void RecordView(const Zone &gr,double t) {
    int z=!std::strcmp(gr.Name,"bar");RenderedEffect[z]=gr.Effect;RenderedPalette[z]=gr.PalR;RenderedTime[z]=t;
    RenderedBalance[z]=gr.Balance;RenderedMaster[z]=gr.Master;RenderedBrightness[z]=gr.Brightness;RenderedLoop[z]=gr.Loop;RenderedReverse[z]=gr.Reverse;RenderedMirror[z]=gr.Mirror;
}
static void GroupPal(const Zone &gr,double f,double *r,double *g,double *b) {(void)gr;LastPalette=f;*r=TestColour[0];*g=TestColour[1];*b=TestColour[2];}
static void Fade(double r,double g,double b,double w,double *rr,double *gg,double *bb) {LastColour[0]=r;LastColour[1]=g;LastColour[2]=b;*rr=*gg=*bb=w;}
static void SetZoneG(const Zone &gr,int slot,double r,double g,double b) {(void)gr;CHECK(r==g&&g==b);std::copy(LastColour,LastColour+3,TestRGB[slot]);TestGlow[slot]=r;TestPalette[slot]=LastPalette;GroupPalette[!std::strcmp(gr.Name,"bar")][slot]=LastPalette;GroupGlow[!std::strcmp(gr.Name,"bar")][slot]=r*gr.Master*gr.Brightness;}
static Zone inactive;
static void BlankGroup(const Zone &gr) {for(int i=0;i<gr.N;i++) {GroupGlow[!std::strcmp(gr.Name,"bar")][i]=0;if(&gr!=&inactive) TestGlow[i]=0;}}
static double Now=0,OverlayUntil=0;
static void ApplyLive() {}
static void TickInputs(double dt) {(void)dt;rawAliveSound=TestSound;rawAliveBeat=TestBeat;aliveSoundFresh=Inputs.Playback||Inputs.Microphone;}
static void TickHeadInputs() {}
static void DrawBattery(const Zone *gr) {BlankGroup(*gr);}
static void DrawCpu(const Zone *gr) {BlankGroup(*gr);}
#include "lighting_alive_policy_render_subject.h"
// A fresh Zone below denotes an independent engine fixture. Pair tests call
// AdvanceAlive once per frame, exactly as production Frame does.
static void ResetShared() {sharedAlive.Reset();faceFollow.Reset();faceTracked=false;HeadPaused=false;hearing.Reset();aliveClock=aliveRemainder=0;aliveSource=nullptr;aliveSourceIndex=-1;}
static void StepPair(Zone &key,Zone &bar,double dt) {
    Groups[0]=&key;Groups[1]=&bar;AliveKeysMode=AliveBarMode=-1;
    RenderedEffect[0]=RenderedEffect[1]=nullptr;
    Frame(Now+dt,dt);
}
static void StepGroup(Zone &gr,int z,double dt) {
    if(aliveSource!=&gr) ResetShared();
    inactive.Enabled=false;inactive.Creature.Reset();
    if(z==0) StepPair(gr,inactive,dt);else StepPair(inactive,gr,dt);
}

#include "alive_trace.h"
#include "lighting_alive_policy_trace_subject.h"
struct LASTINPUT {uint32_t size,tick;};
static uint32_t ActivityTick=0xfffffff0,ActivityNow=34;
static bool ActivityOk=true,ActivityThrow=false;
static int ActivityCalls;
static bool GetLastInputInfo(LASTINPUT &input) {
    ActivityCalls++;CHECK(input.size==sizeof(LASTINPUT));
    if(ActivityThrow) throw 1;
    input.tick=ActivityTick;return ActivityOk;
}
static uint32_t GetTickCount() {return ActivityNow;}
struct ActivityReplay {
    float IdleSeconds=60;
#include "lighting_alive_activity_subject.h"
};
static Zone ShapeZone(int n=4) {Zone gr;gr.N=n;gr.Name=n==12?"bar":"kbd";for(int i=0;i<n;i++) gr.Pos[i]=i/(double)(n-1);return gr;}
static void GroupSeconds(Zone &gr,double seconds,int rate=60,int z=0) {
    if(!gr.Creature.Ready) ResetShared();
    int frames=(int)std::ceil(rate*seconds);
    for(int i=0;i<frames;i++) StepGroup(gr,z,std::min(1.0/rate,seconds-i/(double)rate));
}
static void Advance(AliveAgent &agent,int rate,double seconds,double activity=0,double load=0,double sound=0,
                    double a=0,double b=0,double c=0,double d=0,double low=0,double speed=1,bool loop=false,double night=0,int permits=15,bool perimeter=false,bool headPermit=false,double headX=-1) {
    int frames=(int)std::ceil(rate*seconds);
    for(int i=0;i<frames;i++) {
        double dt=std::min(1.0/rate,seconds-i/(double)rate);
        agent.Advance(dt,speed,loop,activity,load,sound,a,b,c,d,low,night,permits,perimeter,headPermit,headX);
    }
}
int main(int argc,char **argv) {
    CHECK(argc==2);scenario=argv[1];
    if(!std::strcmp(scenario,"face-only-motion")) {
        double reference=-1;
        for(int rate:{5,60,144,240}) {
            AliveAgent face;
            for(int i=0;i<rate*8;i++) {
                face.FollowFaceOnly(1.0/rate,true,0.0);
                CHECK(face.Ready&&face.Position>=0&&face.Position<=0.5&&std::abs(face.Velocity)<=0.2);
                CHECK(face.Interest==0&&face.SleepStage==0&&face.Engagement==0&&face.Feature(0)==0&&face.Action(0)==0);
            }
            CHECK(face.Goal==0&&face.Position<0.0001);
            for(int i=0;i<rate*3;i++) face.FollowFaceOnly(1.0/rate,true,1.0);
            CHECK(face.Position>0.45&&face.Position<0.65);
            if(reference<0) reference=face.Position;else CHECK(std::abs(reference-face.Position)<1e-11);
            double held=face.Position;
            face.FollowFaceOnly(1,true,-1);CHECK(face.Position==held&&face.Goal==held&&face.Velocity==0);
            for(double bad:{(double)NAN,(double)INFINITY,-2.0,1.001}) face.FollowFaceOnly(1,true,bad);
            CHECK(face.Position==held&&face.Goal==held);
            for(double dt:{0.0,-0.1,1.501,(double)INFINITY,(double)NAN}) face.FollowFaceOnly(dt,true,1);
            CHECK(face.Position==held);
            face.FollowFaceOnly(0,false,1);CHECK(!face.Ready&&face.Position==0.5&&face.Goal==0.5&&face.Velocity==0);
        }
        std::printf("Lighting Alive policy %s passed\n",scenario);return 0;
    }
    if(!std::strcmp(scenario,"face-only-encode")) {
        Zone key=ShapeZone(),bar=ShapeZone(8);key.Effect="facetrack";bar.Effect="static";
        ResetShared();Groups[0]=&key;Groups[1]=&bar;Inputs.Camera=Inputs.HeadTracking=true;
        Inputs.CameraMirror=false;AliveHeadState=3;AliveHeadX=0.9;AliveHeadW=0.2;
        for(int i=0;i<120;i++) StepPair(key,bar,1.0/120);
        unsigned char bytes[64];int length=0;WriteFaceTrace(bytes,length);FaceTrace p;
        CHECK(ParseFaceTrace((const char*)bytes,length,&p)&&p.mask==1&&p.ready&&p.tracked);
        CHECK(p.position>550&&p.position<750&&p.goal==1000);
        CHECK(p.position==(int)(faceFollow.Position*1000+0.5));
        for(int cause=0;cause<5;cause++) {
            Inputs.Camera=cause!=0;Inputs.HeadTracking=cause!=1;HeadPaused=cause==2;OverlayMode=cause==3;
            aliveSource=cause==4?&bar:nullptr;length=0;WriteFaceTrace(bytes,length);
            CHECK(ParseFaceTrace((const char*)bytes,length,&p)&&!p.mask&&!p.ready&&!p.tracked&&!p.position&&!p.goal);
        }
        aliveSource=nullptr;Inputs.Camera=Inputs.HeadTracking=true;HeadPaused=false;OverlayMode=0;
        AliveHeadX=-1;AliveHeadState=8;AdvanceFaceTracking(0.1);length=0;WriteFaceTrace(bytes,length);
        CHECK(ParseFaceTrace((const char*)bytes,length,&p)&&p.ready&&!p.tracked&&p.position==p.goal);
        key.Enabled=false;length=0;WriteFaceTrace(bytes,length);CHECK(length==0);
        std::printf("Lighting Alive policy %s passed\n",scenario);return 0;
    }
    if(!std::strcmp(scenario,"face-only-view")) {
        static int r[2][1]={{255},{11}},g[2][1]={{1},{22}},b[2][1]={{2},{233}};
        static double across[12]={0,0.3,0.7,1},loop[12]={0,0.2,0.6,0.8};
        static double pal[2][12]={{0.1},{0.9}};int balance[2]={40,70};
        ResetShared();Zone key=ShapeZone(),bar=ShapeZone();bar.Name="bar";Groups[0]=&key;Groups[1]=&bar;
        for(int z=0;z<2;z++) {
            Zone &gr=*Groups[z];gr.Enabled=z==1;gr.Effect="facetrack";gr.Master=0.3+z*0.4;gr.Brightness=0.21+z*0.23;
            gr.Balance=&balance[z];gr.Speed=z?5:0.1;gr.Reverse=gr.Mirror=true;gr.Loop=false;
            gr.Equalise=!z;gr.SoftBlend=z;gr.PosAcross=across;gr.PosLoop=loop;
            gr.PalR=r[z];gr.PalG=g[z];gr.PalB=b[z];
            gr.PalW=gr.plR=gr.plG=gr.plB=gr.palGain=pal[z];
            gr.oldR=gr.oldG=gr.oldB=gr.oldGain=gr.oldW=pal[1-z];gr.oldCount=1;
            gr.XfadeLeft=0.23+z*0.1;gr.XfadeTotal=0.8;
            Zone &v=FaceTrackingView(gr,z);
            CHECK(v.Enabled==gr.Enabled&&v.Master==gr.Master&&v.Brightness==gr.Brightness&&v.Balance==gr.Balance);
            CHECK(v.Equalise==gr.Equalise&&v.SoftBlend==gr.SoftBlend&&v.Speed==1&&!v.Reverse&&!v.Mirror&&v.Loop==(z==1));
            CHECK(v.PalR==r[z]&&v.PalG==g[z]&&v.PalB==b[z]&&v.PalW==pal[z]);
            CHECK(v.plR==pal[z]&&v.plG==pal[z]&&v.plB==pal[z]&&v.palGain==pal[z]);
            CHECK(v.oldR==pal[1-z]&&v.oldG==pal[1-z]&&v.oldB==pal[1-z]&&v.oldGain==pal[1-z]&&v.oldW==pal[1-z]&&v.oldCount==1);
            CHECK(v.XfadeLeft==gr.XfadeLeft&&v.XfadeTotal==gr.XfadeTotal);
            for(int i=0;i<4;i++) CHECK(v.Pos[i]==(z?loop[i]:across[i]));
            gr.PosAcross=gr.PosLoop=nullptr;Zone &fallback=FaceTrackingView(gr,z);
            for(int i=0;i<gr.N;i++) CHECK(fallback.Pos[i]==gr.Pos[i]);
            CHECK(gr.Reverse&&gr.Mirror&&!gr.Loop&&gr.Speed==(z?5:0.1));
        }
        std::printf("Lighting Alive policy %s passed\n",scenario);return 0;
    }
    if(!std::strcmp(scenario,"face-only-frame")) {
        static int keyPal[1]={200},barPal[1]={20};
        static double across[12]={0,0.333,0.666,1},loop[12]={0,0.125,0.25,0.375,0.5,0.625,0.75,0.875};
        double reference=-1;
        for(int rate:{5,60,144,240}) for(bool mirror:{false,true}) for(int selected:{0,1,2}) {
            ResetShared();Zone key=ShapeZone(),bar=ShapeZone(8);bar.Name="bar";
            key.Effect=selected==1?"static":"facetrack";bar.Effect=selected==0?"static":"facetrack";
            key.PosAcross=across;bar.PosLoop=loop;key.PalR=keyPal;bar.PalR=barPal;
            key.Reverse=key.Mirror=true;bar.Reverse=bar.Mirror=true;
            key.Speed=0.1;bar.Speed=5;bar.Master=0.371;bar.Brightness=0.42;
            Inputs.HeadTracking=Inputs.Camera=true;Inputs.CameraMirror=mirror;Inputs.BarFront=125;
            AliveHeadState=3;AliveHeadX=0.1;AliveHeadW=0.2;
            for(int i=0;i<rate*12;i++) StepPair(key,bar,1.0/rate);
            double edge=mirror?1:0;
            CHECK(aliveSource==nullptr&&!sharedAlive.Ready&&!key.Creature.Ready&&!bar.Creature.Ready);
            CHECK(faceFollow.Ready&&std::abs(faceFollow.Position-edge)<1e-6&&faceFollow.Goal==edge);
            unsigned char bytes[128]={};int length=0;WriteFaceTrace(bytes,length);FaceTrace decoded;
            CHECK(length==FACE_TRACE_LENGTH&&ParseFaceTrace((const char*)bytes,length,&decoded));
            CHECK(decoded.mask==(selected==0?1:selected==1?2:3)&&decoded.ready&&decoded.tracked&&decoded.goal==edge*1000);
            if(!mirror) {if(reference<0) reference=faceFollow.Position;else CHECK(std::abs(reference-faceFollow.Position)<1e-11);}
            CHECK(key.PalR==keyPal&&bar.PalR==barPal&&RenderedPalette[0]==keyPal&&RenderedPalette[1]==barPal);
            int tracked=selected==0?0:1;
            CHECK(!RenderedMirror[tracked]&&!RenderedReverse[tracked]&&RenderedLoop[tracked]==(tracked==1));
            CHECK(RenderedMaster[0]==key.Master&&RenderedMaster[1]==bar.Master&&RenderedBrightness[1]==0.42);
            CHECK(key.Reverse&&key.Mirror&&bar.Reverse&&bar.Mirror&&key.Speed==0.1&&bar.Speed==5&&!bar.Loop);
            for(int z=0;z<2;z++) {
                Zone &gr=z?bar:key;if(std::strcmp(gr.Effect,"facetrack")) continue;
                double center=z?0.25+faceFollow.Position*0.5:faceFollow.Position;
                for(int i=0;i<gr.N;i++) {
                    double u=z?loop[i]-0.125+0.5:across[i];if(z&&u>=1) u-=1;
                    double distance=u-center;if(z&&distance>0.5) distance-=1;if(z&&distance< -0.5) distance+=1;
                    double pool=std::exp(-0.5*(distance/0.16)*(distance/0.16));
                    CHECK(std::abs(GroupGlow[z][i]-(0.03+0.97*pool)*gr.Master*gr.Brightness)<1e-12);
                    CHECK(std::abs(GroupPalette[z][i]-(u-center)*0.65)<1e-12);
                }
            }
            double before=faceFollow.Position;AliveHeadState=8;AliveHeadX=mirror?0.1:0.9;
            StepPair(key,bar,0.2);CHECK(faceFollow.Position==before&&faceFollow.Goal==before&&!faceTracked);
            AliveHeadX=-1;StepPair(key,bar,1);CHECK(faceFollow.Position==before&&faceFollow.Goal==before&&!faceTracked);
            double quiet[12];std::copy(GroupGlow[tracked],GroupGlow[tracked]+8,quiet);
            Inputs.Computer=Inputs.Microphone=Inputs.Playback=true;TestSound=TestBeat=1;brainLoad=1;AliveMovement=1;
            for(int i=0;i<100;i++) StepPair(key,bar,1);
            for(int i=0;i<(tracked?8:4);i++) CHECK(GroupGlow[tracked][i]==quiet[i]);
            Inputs.HeadTracking=false;StepPair(key,bar,0);CHECK(!faceFollow.Ready&&!faceTracked);
            Inputs.HeadTracking=true;Inputs.Camera=false;StepPair(key,bar,0);CHECK(!faceFollow.Ready);
            Inputs.Camera=true;HeadPaused=true;StepPair(key,bar,0);CHECK(!faceFollow.Ready);
            HeadPaused=false;key.Master=bar.Master=0;StepPair(key,bar,0);CHECK(!faceFollow.Ready&&FaceTrackingMask()==0);
            key.Master=bar.Master=0.565;key.Brightness=bar.Brightness=0;StepPair(key,bar,0);CHECK(!faceFollow.Ready&&FaceTrackingMask()==0);
            key.Brightness=bar.Brightness=1;key.Enabled=bar.Enabled=false;StepPair(key,bar,0);CHECK(!faceFollow.Ready&&FaceTrackingMask()==0);
            key.Enabled=bar.Enabled=true;key.Effect="facetrack";bar.Effect="alive";StepPair(key,bar,0.1);
            CHECK(aliveSource==&bar&&!faceFollow.Ready&&!std::strcmp(key.Effect,"facetrack")&&RenderedPalette[0]==barPal);
        }
        std::printf("Lighting Alive policy %s passed\n",scenario);return 0;
    }

    if(!std::strcmp(scenario,"policy")) {
        const double cases[][10]={
            {0,0,0,0,0,0,0,0,0,0}, {0,0,0,0,0,0,0,0,1,0.4},
            {0.6,0.1,0,0,0,0,0,0,0,0}, {0.24,0.95,0,0,0,0,0,0,0,0},
            {0,0,0.6,0,0,0,0,0,0,0}, {0,0,0,0.65,0,0,0,0,0,0},
            {0,0,0,0,0,0,0.65,0,0,0}, {0,0,0,0,0,0,0,1,0,0}
        };
        const int modes[]={0,1,1,2,3,2,2,0};double left=0,right=0;
        for(int n=0;n<8;n++) {
            double input[10],hidden[12],output[7];std::memcpy(input,cases[n],sizeof(input));
            CHECK(AlivePolicy::Predict(input,hidden,output));int best=0;
            for(int i=0;i<7;i++) {CHECK(std::isfinite(output[i]));if(i<4&&output[i]>output[best]) best=i;}
            CHECK(best==modes[n]);for(int i=4;i<7;i++) CHECK(output[i]>=0&&output[i]<=1);
            if(n==5) left=output[4];
            if(n==6) right=output[4];
        }
        CHECK(left<0.3&&right>0.7&&right-left>0.4);
        double input[10]={},hidden[12],zero[7],invalid[7];CHECK(AlivePolicy::Predict(input,hidden,zero));
        input[0]=NAN;input[1]=INFINITY;input[2]=-INFINITY;
        CHECK(AlivePolicy::Predict(input,hidden,invalid));
        for(int i=0;i<7;i++) CHECK(invalid[i]==zero[i]);
        CHECK(AlivePolicy::Sigmoid(-100)>0&&AlivePolicy::Sigmoid(100)<=1&&AlivePolicy::Sigmoid(0)==0.5);
        // Exact production forward-pass records for independent JSON/Python parity.
        for(int n=0;n<8;n++) {
            std::memcpy(input,cases[n],sizeof(input));CHECK(AlivePolicy::Predict(input,hidden,invalid));
            std::printf("predict %d",n);for(double value:invalid) std::printf(" %.12f",value);std::puts("");
        }
    } else if(!std::strcmp(scenario,"intent")) {
        AliveAgent quiet,left,right,sound,cpu;
        Advance(quiet,60,10);Advance(left,60,10,0,0,0,0.65);Advance(right,60,10,0,0,0,0,0,0,0.65);
        Advance(sound,60,3,0,0,0.6);Advance(cpu,60,3,0.24,0.95);
        CHECK(left.Mode==2&&right.Mode==2&&sound.Mode==3&&cpu.Mode==1&&cpu.Target==0);
        CHECK(left.Goal<0.3&&left.Position<0.35&&right.Goal>0.7&&right.Position>0.65);
        CHECK(right.Position-left.Position>0.35&&std::abs(quiet.Position-right.Position)>0.1);
        CHECK(std::abs(quiet.Goal-left.Goal)>0.05); // a roam can pass near an attended location
        CHECK(sound.Split<quiet.Split&&sound.Pace>=0.18&&sound.Pace<0.3);
        // History is transient but real: identical current inputs/time do not
        // erase heading/position. This cannot be a time-only sine trajectory.
        Advance(left,60,1);Advance(right,60,1);
        CHECK(right.Position-left.Position>0.2);
        AliveAgent idle;int visited=0,modes=0;
        for(int i=0;i<600;i++) {
            Advance(idle,5,0.2);modes|=1<<idle.Mode;
            visited|=1<<std::min(3,(int)(idle.Position*4));
        }
        CHECK((modes&3)==3&&visited==15);
        std::printf("neural idle modes=%x visited=%x; left/right goals %.4f/%.4f\n",modes,visited,left.Goal,right.Goal);
    } else if(!std::strcmp(scenario,"rates")) {
        double reference[300][5]={};int rates[]={5,60,144,240};
        for(int r=0;r<4;r++) {
            AliveAgent agent;int frame=0;
            for(int second=0;second<60;second++) {
                double sound=second>=20&&second<30?0.6:0;
                double a=second>=30&&second<40?0.65:0,d=second>=40&&second<50?0.65:0;
                for(int i=0;i<rates[r];i++) {
                    agent.Advance(1.0/rates[r],1,false,0,0,sound,a,0,0,d,0);frame++;
                    if(frame%rates[r]) continue;
                    double values[]={agent.Position,agent.Goal,agent.Velocity,agent.Split,agent.Pace};
                    for(int k=0;k<5;k++) {
                        if(r==0) reference[second][k]=values[k];
                        else CHECK(std::abs(reference[second][k]-values[k])<1e-11);
                    }
                }
            }
        }
        AliveAgent late,regular;
        for(int i=0;i<100;i++) {
            late.Advance(0.45,1,true,0,0,0.6,0,0,0,0,0);
            late.Advance(0.05,1,true,0,0,0.6,0,0,0,0,0);
            Advance(regular,60,0.5,0,0,0.6,0,0,0,0,0,1,true);
        }
        CHECK(std::abs(late.Position-regular.Position)<1e-11&&late.Mode==regular.Mode);
        // Perception is wall-time based, so equal GROUP time no longer means
        // identical autonomous state history. Saved speed still scales motion.
        AliveAgent slow,normal;
        Advance(slow,60,2,0,0,0,0.8,0,0,0,0,0.1);
        Advance(normal,60,2,0,0,0,0.8);
        std::printf("speed motion %.6f/%.6f modes %d/%d\n",slow.Position,normal.Position,slow.Mode,normal.Mode);
        CHECK(slow.Mode==2&&normal.Mode==2&&slow.Position>0.47&&normal.Position<0.40);
    } else if(!std::strcmp(scenario,"bounds")) {
        for(bool loop:{false,true}) {
            AliveAgent agent;double previous=agent.Position,velocity=0;int changes=0,previousMode=0;double lastChange=-10;
            for(int i=0;i<120*60;i++) {
                double sound=i%48<24?0.7:0,a=i%48>=24?0.8:0;
                agent.Advance(1.0/120,1,loop,0,0,sound,a,0,0,0,0);
                CHECK(agent.Ready&&agent.Position>=0&&agent.Position<=1&&agent.Goal>=0.02&&agent.Goal<=0.98);
                CHECK(agent.Split>=0&&agent.Split<=1&&agent.Pace>=0&&agent.Pace<=1&&agent.Blend>=0&&agent.Blend<=0.85);
                double gap=agent.Position-previous;if(loop&&gap>0.5) gap-=1;else if(loop&&gap< -0.5) gap+=1;
                CHECK(std::abs(gap)<0.0017&&std::abs(agent.Velocity)<=0.2&&std::abs(agent.Velocity-velocity)<0.0048);
                if(agent.Mode!=previousMode) {CHECK(i/120.0-lastChange>=0.299);lastChange=i/120.0;changes++;}
                previous=agent.Position;velocity=agent.Velocity;previousMode=agent.Mode;
            }
            CHECK(changes>0&&changes<201);
        }
        AliveAgent seam;seam.Position=0.98;seam.Goal=0.02;
        seam.Advance(0.1,1,true,0,0,0,0,0,0,0,0);
        CHECK(seam.Velocity>0&&(seam.Position>0.98||seam.Position<0.03));
    } else if(!std::strcmp(scenario,"integration")) {
        Zone left=ShapeZone(),right=ShapeZone();
        brainA=0.65;GroupSeconds(left,10);brainA=0;brainD=0.65;GroupSeconds(right,10);
        CHECK(left.Creature.Mode==2&&right.Creature.Mode==2&&AliveKeysMode==2&&AliveKeysMode!=AliveMood);
        CHECK(left.Creature.Position<0.35&&right.Creature.Position>0.65);
        // Same time/energy/palette, zero local glow: neural steering itself
        // must change rendered output. A status-only network cannot pass.
        RenderGroup(left,10,0);double ll=TestGlow[0],lr=TestGlow[3];
        RenderGroup(right,10,0);CHECK(ll>TestGlow[0]*1.15&&TestGlow[3]>lr*1.15);
        Zone shape=ShapeZone(12);shape.Creature.Ready=true;shape.Creature.Blend=0.85;shape.Creature.Position=0.7;
        shape.Creature.Split=0.02;double gathered=AliveBody(shape,0.12,5);
        shape.Creature.Split=0.8;double separated=AliveBody(shape,0.12,5);
        CHECK(separated>gathered+0.25); // network split output changes the body, not just a label
        brainD=0;brainA=0.65;Zone reverse=ShapeZone();reverse.Reverse=true;GroupSeconds(reverse,10);
        CHECK(reverse.Creature.Position<0.35);
        RenderGroup(SharedAliveView(reverse,0),10,0);CHECK(TestGlow[0]>TestGlow[3]*1.15);
        Zone mirrored=ShapeZone();mirrored.Mirror=true;GroupSeconds(mirrored,10);
        RenderGroup(SharedAliveView(mirrored,0),10,0);CHECK(mirrored.Creature.Position<0.35);
        Inputs.CameraMirror=true;Zone selfie=ShapeZone();GroupSeconds(selfie,10);CHECK(selfie.Creature.Position>0.65);
        Inputs.CameraMirror=false;brainA=0;
        for(int reason=0;reason<4;reason++) {
            Zone off=left;
            if(reason==0) off.Enabled=false;else if(reason==1) off.Master=0;else if(reason==2) off.Brightness=0;else off.Effect="static";
            AliveKeysMode=AliveBarMode=-1;StepGroup(off,0,0.2);
            CHECK(!off.Creature.Ready&&off.Creature.Position==0.5&&off.Creature.Mode==0&&off.Creature.Blend==0);
            CHECK(AliveKeysMode==-1&&AliveBarMode==-1);
        }
        TestSound=0.65;Zone sound=ShapeZone();GroupSeconds(sound,4);
        CHECK(sound.Creature.Mode==3&&AliveKeysMode==3&&sound.Creature.Pace>=0.18&&sound.Creature.Pace<0.3);TestSound=0;
        Zone key=ShapeZone(),bar=ShapeZone(12);bar.Speed=2;bar.Loop=true;
        for(int i=0;i<600;i++) {StepPair(key,bar,1.0/60);}
        CHECK(std::abs(key.Phase-10)<1e-11&&std::abs(bar.Phase-20)<1e-11);
        CHECK(key.Creature.Position==bar.Creature.Position&&key.Creature.Energy==bar.Creature.Energy&&AliveKeysMode==key.Creature.Mode&&AliveBarMode==key.Creature.Mode);
        CHECK(key.Master==0.565&&key.Brightness==0.77&&key.Speed==1&&bar.Speed==2);
        // Render across ring antipodes, wrap and changing intentions. No
        // circular-coordinate crossfade snap; seam is closed at ALL times.
        Zone ring=ShapeZone(12);ring.Loop=true;double previous[12]={};
        for(int i=0;i<240*48;i++) {
            brainA=i<240*24?0.65:0;brainD=i>=240*24?0.65:0;
            StepGroup(ring,0,1.0/240);CHECK(std::abs(TestGlow[0]-TestGlow[11])<1e-12);
            if(i) for(int j=0;j<12;j++) CHECK(std::abs(TestGlow[j]-previous[j])<0.009);
            std::memcpy(previous,TestGlow,sizeof(previous));
        }
        // Neural intent cannot raise the shader above its established
        // envelope or return a non-finite colour.
        for(double value:TestGlow) CHECK(std::isfinite(value)&&value>0&&value<=1);
    } else if(!std::strcmp(scenario,"responsiveness")) {
        for(int rate:{5,60,144,240}) for(double speed:{0.1,0.25,1.0,5.0}) {
            AliveAgent agent;Advance(agent,rate,2,0,0,0,0,0,0,0,0,speed);
            Advance(agent,rate,0.4,0,0,0,0.8,0,0,0,0,speed);
            CHECK(agent.Candidate==2&&agent.Mode==2&&agent.Goal<0.3&&agent.Feature(3)==0.8);
            Advance(agent,rate,0.4,0,0,0.6,0,0,0,0,0,speed);
            CHECK(agent.Candidate==3&&agent.Mode==2&&agent.Feature(2)==0.6&&agent.Target==3);
            CHECK(agent.Reason==4&&agent.TargetAge>0.39); // fast perception, slower loss grace
            Advance(agent,rate,3.0,0,0,0.6,0,0,0,0,0,speed);
            CHECK(agent.Mode==3&&agent.Target==2);
        }
        AliveAgent sampled;sampled.Advance(0.01,0.1,false,0.7,0.2,0.1,0.8,0,0,0,0);
        double hidden=sampled.Hidden(0),score=sampled.Score(0);
        sampled.Advance(0.02,0.1,false,0,0,0,0,0,0,0.8,0);
        CHECK(sampled.Feature(0)==0.7&&sampled.Feature(3)==0.8&&sampled.Feature(6)==0&&sampled.Hidden(0)==hidden&&sampled.Score(0)==score);
        sampled.Advance(0.04,0.1,false,0,0,0,0,0,0,0.8,0);
        CHECK(sampled.Feature(0)==0&&sampled.Feature(6)==0.8&&sampled.Candidate==2);
        sampled.Reset();CHECK(sampled.Candidate==0&&sampled.Feature(0)==0&&sampled.Hidden(0)==0&&sampled.Score(0)==0&&sampled.Action(0)==0);
    } else if(!std::strcmp(scenario,"activity")) {
        ActivityReplay s;s.PollActivity();CHECK(std::abs(s.IdleSeconds-0.05f)<1e-7&&ActivityCalls==1);
        ActivityOk=false;s.PollActivity();CHECK(s.IdleSeconds==60);
        ActivityOk=true;ActivityThrow=true;s.IdleSeconds=0;s.PollActivity();CHECK(s.IdleSeconds==60&&ActivityCalls==3);
    } else if(!std::strcmp(scenario,"palette")) {
        for(bool loop:{false,true}) {
            Zone gr=ShapeZone(12);gr.Loop=loop;gr.Creature.Ready=true;gr.Creature.Blend=0.85;
            gr.Creature.Position=0.4;gr.Creature.Split=0.35;
            RenderGroup(gr,0,0);double before[12];std::memcpy(before,TestPalette,sizeof(before));
            // A held neural pose has moving muscle, not an endless hue
            // conveyor. Four old palette turns over 48s must NOT pass.
            RenderGroup(gr,48,0);
            for(int i=0;i<12;i++) CHECK(std::abs(TestPalette[i]-before[i])<0.181);
            if(loop) {
                gr.Creature.Position=0.99999;RenderGroup(gr,10,0);std::memcpy(before,TestPalette,sizeof(before));
                gr.Creature.Position=0.00001;RenderGroup(gr,10,0);
                for(int i=0;i<12;i++) {
                    double delta=TestPalette[i]-before[i];delta-=std::round(delta);
                    CHECK(std::abs(delta)<0.0001); // wrap is exactly one palette turn
                }
            }
        }
    } else if(!std::strcmp(scenario,"telemetry")) {
        Zone keys=ShapeZone(),bar=ShapeZone(12);bar.Reverse=true;bar.Mirror=true;bar.Loop=true;
        Groups[0]=&keys;Groups[1]=&bar;Inputs.Computer=Inputs.Playback=Inputs.Microphone=Inputs.Camera=true;
        ResetShared();brainA=0.8;
        for(int i=0;i<120;i++) StepPair(keys,bar,1.0/60);
        brainA=0;
        AliveActivity=0.625;AliveSound=0.875;AliveMovement=0.425;hearing.Level=0.8;hearing.Rhythm=0.625;hearing.Startle=0.875;
        unsigned char bytes[ALIVE_TRACE_LENGTH+2];std::memset(bytes,0xcd,sizeof(bytes));int length=0;
        WriteAliveTrace(bytes+1,length);CHECK(length==ALIVE_TRACE_LENGTH&&bytes[0]==0xcd&&bytes[sizeof(bytes)-1]==0xcd);
        AliveTrace parsed;CHECK(ParseAliveTrace((const char*)bytes+1,length,&parsed));
        CHECK(parsed.mask==15&&parsed.live[0]==625&&parsed.live[1]==875&&parsed.live[2]==425);
        CHECK(parsed.clock==1&&parsed.nightStart==23&&parsed.nightEnd==7&&parsed.barFront==500);
        CHECK(parsed.owner==1&&parsed.soundLevel==TraceUnit(hearing.Level)&&parsed.rhythm==625&&parsed.startle==875);
        CHECK(parsed.listeningStyle==sharedAlive.ListeningStyle&&parsed.boredom==TraceUnit(sharedAlive.Boredom)&&parsed.engagement==TraceUnit(sharedAlive.Engagement));
        for(int z=0;z<2;z++) {
            AliveAgent &a=Groups[z]->Creature;AliveGroupTrace &g=parsed.group[z];
            CHECK(g.flags==(z==0?1:9)&&g.mode==a.Mode+1&&g.candidate==a.Candidate+1);
            CHECK(g.position==TraceUnit(a.Position)&&g.goal==TraceUnit(a.Goal));
            CHECK(g.velocity==TraceUnit(0.5+a.Velocity*0.5)*2-1000);
            CHECK(g.split==TraceUnit(a.Split)&&g.pace==TraceUnit(a.Pace));
            double input[10],hidden[12],output[7];
            for(int i=0;i<10;i++) {input[i]=a.Feature(i);CHECK(g.input[i]==TraceUnit(input[i]));}
            CHECK(AlivePolicy::Predict(input,hidden,output));
            for(int i=0;i<12;i++) CHECK(g.hidden[i]==TraceUnit(0.5+hidden[i]*0.5)*2-1000);
            for(int i=0;i<4;i++) CHECK(g.score[i]==TraceUnit(AlivePolicy::Sigmoid(output[i])));
            for(int i=0;i<3;i++) CHECK(g.action[i]==TraceUnit(output[i+4]));
            CHECK(g.energy==TraceUnit(a.Energy)&&g.interest==TraceUnit(a.Interest)&&g.habituation==TraceUnit(a.Habituation)&&g.novelty==TraceUnit(a.Novelty));
            CHECK(g.depth==TraceUnit(a.SleepDepth)&&g.night==TraceUnit(a.Night)&&g.stage==a.SleepStage&&g.reason==a.Reason&&g.event==a.LastEvent);
            CHECK(g.commit==TraceSeconds(a.CommitLeft)&&g.targetAge==TraceSeconds(a.TargetAge)&&g.sleepLeft==TraceSeconds(a.SleepLeft)&&g.eventAge==TraceSeconds(a.EventAge));
            CHECK(g.target==a.Target&&g.behaviour==a.BehaviourCandidate+1);
            for(int i=0;i<4;i++) CHECK(g.drive[i]==TraceUnit(a.Drive(i)));
        }
        for(int reason=0;reason<5;reason++) {
            Zone off=keys;
            if(reason==0) off.Enabled=false;else if(reason==1) off.Master=0;else if(reason==2) off.Brightness=0;
            else if(reason==3) off.Effect="static";else OverlayMode=1;
            Groups[0]=&off;length=0;WriteAliveTrace(bytes+1,length);
            CHECK(ParseAliveTrace((const char*)bytes+1,length,&parsed)&&parsed.group[0].flags==0&&parsed.group[0].mode==0);
            for(int i=0;i<10;i++) CHECK(parsed.group[0].input[i]==0);
            OverlayMode=0;
        }
        Groups[0]=&keys;Groups[1]=&bar;ResetShared();
        sharedAlive.awakeAge=200;sharedAlive.Energy=0.3;TestSys.LocalHour=1;AliveSound=AliveActivity=AliveMovement=0;
        for(int i=0;i<60*65;i++) StepPair(keys,bar,1.0/60);
        CHECK(keys.Creature.SleepStage==3);length=0;WriteAliveTrace(bytes+1,length);
        CHECK(ParseAliveTrace((const char*)bytes+1,length,&parsed));
        CHECK(parsed.group[0].stage==keys.Creature.SleepStage&&parsed.group[0].depth==TraceUnit(keys.Creature.SleepDepth));
        CHECK(parsed.group[0].sleepLeft==TraceSeconds(keys.Creature.SleepLeft)&&parsed.group[0].night==1000&&parsed.group[0].event==7);
        Zone held=ShapeZone();TestSys.LocalHour=-1;ResetShared();brainA=0.8;
        StepGroup(held,0,0.01);brainA=0;length=0;WriteAliveTrace(bytes+1,length);
        CHECK(ParseAliveTrace((const char*)bytes+1,length,&parsed)&&parsed.group[0].mode==1&&parsed.group[0].candidate==3);
        Groups[0]=&keys;Groups[1]=&bar;length=0;StepPair(keys,bar,0.1);
        keys.Creature.SampleMask=8;length=0;WriteAliveTrace(bytes+1,length);
        CHECK(ParseAliveTrace((const char*)bytes+1,length,&parsed)&&parsed.group[0].flags==0);
        keys.Creature.SampleMask=15;
        for(int mask=0;mask<16;mask++) {
            Inputs.Computer=mask&1;Inputs.Playback=mask&2;Inputs.Microphone=mask&4;Inputs.Camera=mask&8;
            length=0;WriteAliveTrace(bytes+1,length);CHECK(ParseAliveTrace((const char*)bytes+1,length,&parsed)&&parsed.mask==mask);
        }
    } else if(!std::strcmp(scenario,"commitment")) {
        AliveAgent held;Advance(held,60,2,0,0,0,0.8);double goal=held.Goal;
        CHECK(held.Target==3&&held.Interest>0.9&&held.CommitLeft>4);
        Advance(held,60,8,0,0,0.6,0.8);
        CHECK(held.Candidate==3&&held.Mode==2&&held.Target==3&&held.Interest>0.5);
        CHECK(held.Goal==goal&&held.BehaviourCandidate==2&&held.Reason==1); // weaker competing sound does not steal focus
        AliveAgent track;Advance(track,60,2,0,0,0,0.65);double locked=track.Goal;
        Advance(track,60,2,0,0,0,0.65,0,0,0.75);
        CHECK(track.Mode==2&&track.Target==3&&track.Goal==locked); // another region must earn a retarget too
        AliveAgent strong;Advance(strong,60,2,0,0,0,0.65);
        Advance(strong,60,0.8,0,0,1,0.65);
        CHECK(strong.Mode==3&&strong.Target==2&&strong.LastEvent==13&&strong.EventAge<0.8);
        double soundGoal=strong.Goal;Advance(strong,60,4,0,0,1,0.65);CHECK(strong.Goal==soundGoal);
        AliveAgent lost;Advance(lost,60,2,0,0,0,0.65);goal=lost.Goal;
        Advance(lost,60,1.5,0,0,0,0,0,0,0.65);
        CHECK(lost.Target==3&&lost.Mode==2&&lost.Goal==goal&&lost.TargetAge>1.49&&lost.Reason==4);
        Advance(lost,60,2,0,0,0,0,0,0,0.65);
        CHECK(lost.Target==6&&lost.Mode==2&&lost.Goal>0.7&&lost.LastEvent==5);
        AliveAgent flicker;Advance(flicker,60,2,0,0,0,0.65);goal=flicker.Goal;
        for(int i=0;i<5;i++) {Advance(flicker,60,0.2);Advance(flicker,60,0.2,0,0,0,0.65);}
        CHECK(flicker.Mode==2&&flicker.Target==3&&flicker.Goal==goal&&flicker.TargetAge==0);
    } else if(!std::strcmp(scenario,"habituation")) {
        for(int source=0;source<3;source++) {
            AliveAgent agent;double sound=source==0?0.7:0,move=source==1?0.65:0,load=source==2?0.95:0;
            Advance(agent,60,3,0,load,sound,move);
            if(source==2) {
                CHECK(agent.Mode==1&&agent.Target==0);Advance(agent,60,60,0,load);
                CHECK(agent.Mode==1&&agent.Target==0&&agent.habit[1]>0.9);
                continue; // load is context, never a fabricated Tracking target
            }
            CHECK(agent.Target!=0&&agent.Interest>0.9);
            int changes=0,previous=agent.Mode;double firstInterest=agent.Interest;
            for(int i=0;i<60*60;i++) {
                agent.Advance(1.0/60,1,false,0,load,sound,move,0,0,0,0);
                changes+=agent.Mode!=previous;previous=agent.Mode;
            }
            CHECK(changes>0&&changes<6&&agent.Mode!=agent.Candidate&&agent.BehaviourCandidate==agent.Mode);
            CHECK(agent.Habituation>0.9&&agent.Interest<firstInterest-0.7&&agent.Target==0);
            CHECK(agent.LastEvent==3&&agent.Energy<0.75);
        }
    } else if(!std::strcmp(scenario,"sleep-cycle")) {
        double dayNap=0,nightNap=0;
        for(int ep=0;ep<3;ep++) {
            AliveAgent agent;int stages=0;bool napped=false;double startEnergy=0,start=0;
            for(int i=0;i<5*1400;i++) {
                agent.Advance(0.2,1,false,0,0,0,0,0,0,0,0,ep==0?0:1,ep==2?0:15);
                CHECK(agent.Energy>=0&&agent.Energy<=1&&agent.SleepDepth>=0&&agent.SleepDepth<=1);
                stages|=1<<agent.SleepStage;
                if(agent.SleepStage!=0&&!napped) {napped=true;start=i/5.0;startEnergy=agent.Energy;CHECK(agent.Target==0&&agent.SleepLeft>120);}
                if(napped&&agent.SleepStage==0) {CHECK(agent.Energy>startEnergy+0.25&&agent.Energy>=0.45);break;}
            }
            CHECK(napped&&(stages&23)==23); // awake, drowsy, light, waking
            if(ep==0) {dayNap=start;CHECK(!(stages&8));}
            else if(ep==1) {nightNap=start;CHECK(stages&8);}
            else {CHECK(start==dayNap&&agent.Night==0);} // Computer Off masks clock too
        }
        CHECK(dayNap>300&&dayNap<1100&&nightNap>=180&&nightNap<dayNap-200);
        std::printf("animation naps: day %.1fs, night preference %.1fs (not hardware/user fatigue)\n",dayNap,nightNap);
    } else if(!std::strcmp(scenario,"sleep-wake")) {
        AliveAgent light;light.awakeAge=200;light.Energy=0.3;
        Advance(light,60,20);CHECK(light.SleepStage==2&&light.SleepDepth>0.55&&light.Mode==0);
        Advance(light,60,0.8,0,0,0.7);CHECK(light.SleepStage==4&&light.LastEvent==9);
        Advance(light,60,5);CHECK(light.SleepStage==0&&light.Energy>0.3&&light.Energy<0.40);
        AliveAgent deep;deep.awakeAge=200;deep.Energy=0.3;
        Advance(deep,60,65,0,0,0,0,0,0,0,0,1,false,1);
        CHECK(deep.SleepStage==3&&deep.SleepDepth>0.85&&deep.CommitLeft==0);
        double left=deep.SleepLeft;Advance(deep,60,0.2,0,0,1,0,0,0,0,0,1,false,0);
        CHECK(deep.SleepStage==3&&deep.SleepLeft<left&&deep.SleepLeft>left-0.21); // clock change cannot skip sleep
        Advance(deep,60,1);CHECK(deep.SleepStage==3);
        Advance(deep,60,1,0,0,0.7);CHECK(deep.SleepStage==3); // deep needs sustained evidence
        Advance(deep,60,0.6,0,0,0.7);CHECK(deep.SleepStage==4&&deep.LastEvent==9);
        AliveAgent background;background.awakeAge=200;background.Energy=0.3;
        Advance(background,60,90,0,0,0.95,0,0,0,0,0,1,false,1);
        CHECK(background.SleepStage==0&&background.Energy<0.3); // sustained meaningful sound keeps even a tired creature awake
        AliveAgent active;Advance(active,5,300,0.6,0,0,0,0,0,0,0,1,false,1);
        CHECK(active.SleepStage==0&&active.Night==1); // clock preference is not scheduled sleep
    } else if(!std::strcmp(scenario,"supervisor-time")) {
        double reference[4]={};
        int rateIndex=0;
        for(int rate:{5,60,144,240}) {
            AliveAgent agent;Advance(agent,rate,350,0,0,0,0,0,0,0,0,1,false,1);
            CHECK(agent.SleepStage==3);
            double values[]={agent.Energy,agent.SleepDepth,agent.SleepLeft,agent.EventAge};
            for(int i=0;i<4;i++) {if(rateIndex==0) reference[i]=values[i];else CHECK(std::abs(reference[i]-values[i])<1e-10);}
            rateIndex++;
        }
        double duration=-1;
        for(double speed:{0.1,1.0,8.0}) {
            AliveAgent a;a.awakeAge=200;a.Energy=0.3;
            Advance(a,60,65,0,0,0,0,0,0,0,0,speed,false,1);
            CHECK(a.SleepStage==3&&a.SleepDepth>0.85);
            if(duration<0) duration=a.SleepLeft;else CHECK(a.SleepLeft==duration);
            double before=a.SleepLeft;
            Advance(a,60,1,0,0,0,0,0,0,0,0,speed,false,1);
            CHECK(std::abs(before-a.SleepLeft-1.0)<1e-10);before=a.SleepLeft;
            a.Advance(900,speed,false,0,0,0,0,0,0,0,0,0);
            CHECK(a.SleepLeft==before); // no unbounded post-suspend catch-up
        }
    } else if(!std::strcmp(scenario,"revoke-memory")) {
        for(int source=0;source<3;source++) {
            AliveAgent a;Advance(a,60,3,0,source==0?0.95:0,source==1?0.7:0,source==2?0.65:0);
            CHECK((source==0?a.Target==0&&a.Mode==1:a.Target!=0)&&a.CommitLeft>0);
            double p=a.Position;
            int mask=source==0?14:source==1?9:7;
            a.Advance(0,1,false,1,1,1,1,1,1,1,1,1,mask);
            CHECK(a.Target==0&&a.Interest==0&&(source==0||a.Goal==p)&&a.Position==p&&(source==0||a.LastEvent==11)&&a.SampleMask==-1);
            for(int i=0;i<8;i++) {bool masked=i<2||i==7?!(mask&1):i==2?!(mask&6):!(mask&8);if(masked) CHECK(a.Feature(i)==0);}
            Advance(a,60,1,0,0,0,0,0,0,0,0,1,false,0,mask);
            CHECK(a.SampleMask==mask&&a.Target==0&&(source==0||a.LastEvent==11||a.Mode==1));
            a.SleepStage=3;a.SleepDepth=0.92;a.SleepLeft=400;a.Reset();
            CHECK(!a.Ready&&a.SleepStage==0&&a.Target==0&&a.LastEvent==0&&a.SleepLeft==0&&a.SleepDepth==0&&a.Energy==0.78&&a.Interest==0);
            for(int i=0;i<7;i++) CHECK(a.baseline[i]==0&&a.habit[i]==0&&a.eventLevel[i]==0&&a.sleepBackground[i]==0);
        }
        AliveAgent adapted;Advance(adapted,60,45,0,0,0.7);CHECK(adapted.habit[2]>0.8);
        adapted.Reset();for(int i=0;i<7;i++) CHECK(adapted.habit[i]==0&&adapted.baseline[i]==0&&adapted.sleepBackground[i]==0);
    } else if(!std::strcmp(scenario,"sleep-hold")) {
        for(int rate:{5,60,144,240}) for(bool loop:{false,true}) for(double position:{0.0,0.23,0.98}) {
            AliveAgent a;a.Ready=true;a.Position=position;a.Goal=0.9;a.Velocity=0.15;
            a.Mode=2;a.Target=7;a.FrontFocus=0.9;a.Energy=0.2;a.Night=1;
            a.BeginSleep();CHECK(a.Position==position&&a.Goal==position&&a.Velocity==0&&a.SleepStage==1);
            double previous=0;
            for(int i=0;i<rate*65;i++) {
                a.Advance(1.0/rate,1,loop,0,0,0,0,0,0,0,0,1);
                CHECK(a.Position==position&&a.Goal==position&&a.Velocity==0&&a.FrontFocus==0.9);
                CHECK(a.SleepBlend>=previous&&a.SleepBlend<=1&&a.SleepBlend-previous<=0.1);previous=a.SleepBlend;
            }
            CHECK(a.SleepStage==3&&a.SleepBlend>0.999999&&a.Energy>0.2&&a.Energy<0.4);
            AliveAgent bar;bar.CopyFrom(a,true);CHECK(bar.SleepBlend==a.SleepBlend);
            CHECK(std::abs(bar.Position-(0.5+(position-0.5)*0.55))<1e-12);
            double before=a.SleepBlend;a.Advance(900,1,loop,0,0,0,0,0,0,0,0,1);CHECK(a.SleepBlend==before);
            a.Wake(9);Advance(a,rate,4,0,0,0,0,0,0,0,0,1,loop,1);
            CHECK(a.SleepStage==4&&a.SleepBlend<0.14&&a.SleepBlend>0.13&&a.FrontFocus<0.01);
            a.Reset();CHECK(a.SleepBlend==0&&a.SleepOffset==0&&a.SleepStage==0&&a.Velocity==0);
        }
        // The entry/wake crossfade is wall-time even at extreme saved speeds.
        for(int rate:{5,60,144,240}) for(double speed:{0.1,8.0}) {
            AliveAgent a;a.Energy=0.2;a.Night=1;a.BeginSleep();
            for(int i=0;i<rate*2;i++)a.Advance(1.0/rate,speed,false,0,0,0,0,0,0,0,0,1);
            double entered=1-std::exp(-1.0);CHECK(std::abs(a.SleepBlend-entered)<1e-12);
            a.Wake(9);
            for(int i=0;i<rate*2;i++)a.Advance(1.0/rate,speed,false,0,0,0,0,0,0,0,0,1);
            CHECK(std::abs(a.SleepBlend-entered*std::exp(-1.0))<1e-12);
        }
        // Actual shared Frame, both palette owners, wildly different saved geometry.
        for(int owner=0;owner<2;owner++) for(int rate:{5,240}) {
            ResetShared();Zone keys=ShapeZone(4),bar=ShapeZone(12);bar.Name="bar";
            keys.Effect=owner==0?"alive":"rainbow";bar.Effect=owner==1?"alive":"gradient";
            keys.Speed=8;bar.Speed=0.1;keys.Reverse=keys.Loop=bar.Mirror=true;
            Inputs.Computer=true;Inputs.Clock=true;Inputs.Camera=Inputs.Playback=Inputs.Microphone=false;TestSys.LocalHour=1;
            StepPair(keys,bar,0.2);sharedAlive.Position=0.23;sharedAlive.Goal=0.9;sharedAlive.Velocity=0.15;
            sharedAlive.FrontFocus=0.9;sharedAlive.Energy=0.2;sharedAlive.Night=1;sharedAlive.BeginSleep();
            for(int i=0;i<rate*65;i++) StepPair(keys,bar,1.0/rate);
            CHECK(keys.Creature.SleepStage==3&&bar.Creature.SleepStage==3&&keys.Creature.SleepBlend>0.999999);
            CHECK(std::abs(keys.Creature.Position-0.23)<1e-12&&std::abs(bar.Creature.Position-0.3515)<1e-12);
            CHECK(keys.Creature.SleepBlend==bar.Creature.SleepBlend&&keys.Speed==8&&bar.Speed==0.1&&keys.Reverse&&keys.Loop&&bar.Mirror);
            keys.Master=bar.Master=0;StepPair(keys,bar,0);CHECK(!sharedAlive.Ready&&keys.Creature.SleepBlend==0&&bar.Creature.SleepBlend==0);
        }
    } else if(!std::strcmp(scenario,"sleep-breathe")) {
        for(double t=-10;t<10;t+=0.03125) {
            double w=(1+std::sin(t*1.6*3.14159265358979323846))/2;
            CHECK(std::abs(AliveMath::Breathe(t)-(0.02+0.98*w*w))<1e-15);
            CHECK(AliveMath::Breathe(t)>=0.02&&AliveMath::Breathe(t)<=1);
        }
        for(bool loop:{false,true}) for(bool reverse:{false,true}) for(bool mirror:{false,true}) {
            Zone gr=ShapeZone(12);gr.Loop=loop;gr.Reverse=reverse;gr.Mirror=mirror;
            gr.Creature.Ready=true;gr.Creature.Position=0.4;gr.Creature.SleepDepth=0.92;gr.Creature.SleepBlend=1;
            double bright[12],dim[12],palette[12];RenderGroup(gr,1.25,0);
            std::memcpy(bright,TestGlow,sizeof(bright));std::memcpy(palette,TestPalette,sizeof(palette));
            RenderGroup(gr,3.75,0);std::memcpy(dim,TestGlow,sizeof(dim));
            double center=reverse?0.6:0.4;
            for(int i=0;i<12;i++) {
                double u=PosOf(gr,i),d=Gap(gr,u,center)/0.16;
                double local=std::exp(-0.5*d*d)*(1-0.55*0.92);
                CHECK(std::abs(bright[i]-local)<1e-12&&std::abs(dim[i]-0.02*local)<1e-12);
                CHECK(TestPalette[i]==palette[i]&&bright[i]<=1&&dim[i]>=0);
            }
            gr.Creature.Split=0.9;gr.Creature.Pace=1;gr.Creature.ComputerPressure=1;
            RenderGroup(gr,6.25,0);for(int i=0;i<12;i++) CHECK(std::abs(TestGlow[i]-bright[i])<1e-12);
            gr.Creature.ComputerPressure=0;gr.Creature.SleepBlend=0;RenderGroup(gr,1.25,0);double awake[12];std::memcpy(awake,TestGlow,sizeof(awake));
            gr.Creature.SleepBlend=0.5;RenderGroup(gr,1.25,0);
            for(int i=0;i<12;i++) CHECK(std::abs(TestGlow[i]-(awake[i]+bright[i])*0.5)<1e-12);
            CHECK(gr.Creature.Position==0.4&&gr.Creature.Goal==0.5); // drawing is read-only
        }
    } else if(!std::strcmp(scenario,"front-colour")) {
        Inputs.CameraMirror=false;Inputs.BarFront=125;
        for(bool loop:{false,true}) for(bool reverse:{false,true}) for(bool mirror:{false,true}) {
            Zone gr=ShapeZone(12);gr.Name="bar";gr.Loop=loop;gr.Reverse=reverse;gr.Mirror=mirror;
            gr.Creature.Ready=true;gr.Creature.Blend=0.85;gr.Creature.Position=0.4;
            double centre=reverse?0.6:0.4;
            double sample=mirror?centre/2:centre;
            gr.Pos[0]=AliveMath::BarPosition(sample,0.125,loop);
            RenderGroup(gr,12,0);CHECK(std::abs(TestPalette[0])<1e-12);
            double coord=TestPalette[0];
            aliveEnergy=1;roomLight=1;RenderGroup(gr,40,0);
            CHECK(TestPalette[0]==coord); // head hue cannot slide with energy, room or muscle
            double awakeGlow=TestGlow[0];gr.Creature.SleepDepth=0.92;RenderGroup(gr,40,0);CHECK(TestGlow[0]<awakeGlow&&TestGlow[0]>0);
            gr.Creature.SleepDepth=0;
        }
        Zone bar=ShapeZone(12);bar.Name="bar";bar.Loop=true;bar.Creature.Ready=true;bar.Creature.Position=0.5;
        bar.Pos[0]=0.125;bar.Pos[1]=0.625;RenderGroup(bar,0,0);
        CHECK(TestPalette[0]==0&&std::abs(TestPalette[1])==0.5); // two equal colours: first at head, second at back
        Inputs.BarFront=500;aliveEnergy=0.15;roomLight=0;
        Zone sleeper=ShapeZone(12);sleeper.Creature.Ready=true;sleeper.Creature.SleepDepth=0.92;
        RenderGroup(sleeper,20,0);double still[12];std::memcpy(still,TestGlow,sizeof(still));
        sleeper.Creature.SleepOffset=10;RenderGroup(sleeper,30,0);
        for(int i=0;i<12;i++) CHECK(TestGlow[i]==still[i]);
        AliveAgent perimeter;Advance(perimeter,60,10,0,0,0,0.65,0,0,0,0,1,true,0,15,true);
        CHECK(perimeter.Mode==2&&perimeter.Goal>0.25&&perimeter.Goal<0.4);
    } else if(!std::strcmp(scenario,"clock-integration")) {
        Zone gr=ShapeZone();Inputs.Computer=true;Inputs.Clock=true;TestSys.LocalHour=1;
        StepGroup(gr,0,0.1);CHECK(gr.Creature.Night==1);
        Inputs.Clock=false;StepGroup(gr,0,0.1);CHECK(gr.Creature.Night==0);
        Inputs.Clock=true;Inputs.Computer=false;StepGroup(gr,0,0.1);CHECK(gr.Creature.Night==0);
        Inputs.Computer=true;TestSys.LocalHour=-1;StepGroup(gr,0,0.1);CHECK(gr.Creature.Night==0);
        TestSys.LocalHour=12;StepGroup(gr,0,0.1);CHECK(gr.Creature.Night==0);
        TestSys.LocalHour=1;Inputs.NightStart=9;Inputs.NightEnd=17;
        StepGroup(gr,0,0.1);CHECK(gr.Creature.Night==0);
        TestSys.LocalHour=12;StepGroup(gr,0,0.1);CHECK(gr.Creature.Night==1);
    } else if(!std::strcmp(scenario,"head-steering")) {
        Inputs.Computer=Inputs.Playback=false;Inputs.Camera=Inputs.HeadTracking=true;
        for(int rate:{5,60,144,240}) for(bool mirror:{false,true}) for(bool reverse:{false,true}) {
            Inputs.CameraMirror=mirror;Zone gr=ShapeZone();gr.Reverse=reverse;AliveHeadX=0.1;
            GroupSeconds(gr,2,rate);CHECK(gr.Creature.Mode==2&&gr.Creature.Target==7);
            bool swap=mirror;
            CHECK(swap?gr.Creature.Goal>0.8:gr.Creature.Goal<0.2);
            AliveHeadX=0.9;GroupSeconds(gr,2,rate);
            CHECK(swap?gr.Creature.Goal<0.4:gr.Creature.Goal>0.6);
            CHECK(gr.Master==0.565&&gr.Brightness==0.77&&gr.Speed==1&&gr.Phase>3.99);
        }
        Inputs.CameraMirror=false;AliveHeadX=0.1;
        Zone bar=ShapeZone(12);bar.Name="bar";bar.Loop=true;GroupSeconds(bar,3);
        CHECK(bar.Creature.Target==7&&bar.Creature.Goal>0.24&&bar.Creature.Goal<0.27);
        AliveHeadX=0.9;GroupSeconds(bar,3);CHECK(bar.Creature.Goal>0.73&&bar.Creature.Goal<0.76);
        AliveHeadX=-1;
    } else if(!std::strcmp(scenario,"head-range")) {
        for(double width:{0.05,0.2,0.4,0.8,0.99}) for(int rate:{5,60,144,240})
        for(bool mirror:{false,true}) for(int owner:{0,1}) for(int side:{0,1}) {
            ResetShared();Inputs.Computer=Inputs.Playback=false;Inputs.Camera=Inputs.HeadTracking=true;Inputs.CameraMirror=mirror;
            Zone key=ShapeZone(),bar=ShapeZone(12);key.Effect=owner==0?"alive":"static";bar.Effect=owner==1?"alive":"static";
            Inputs.BarFront=125;bar.Reverse=bar.Mirror=true;bar.Loop=false;
            AliveHeadW=width;AliveHeadX=0.5;
            for(int i=0;i<rate;i++) StepPair(key,bar,1.0/rate);
            AliveHeadX=side?1-width*0.5:width*0.5;
            for(int i=0;i<rate*14;i++) StepPair(key,bar,1.0/rate);
            CHECK(key.Creature.Target==7&&bar.Creature.Target==7&&aliveSourceIndex==owner);
            double end=(side!=mirror)?1:0;
            CHECK(std::abs(key.Creature.Goal-end)<0.00001&&std::abs(key.Creature.Position-end)<0.002);
            CHECK(std::abs(bar.Creature.Goal-(0.25+0.5*end))<0.00001&&std::abs(bar.Creature.Position-(0.25+0.5*end))<0.001);
            CHECK(AliveHeadW==width&&AliveHeadX==(side?1-width*0.5:width*0.5)); // raw telemetry stays raw
            CHECK(key.Master==0.565&&bar.Mirror&&bar.Reverse&&!bar.Loop&&Inputs.BarFront==125);
            double before=key.Creature.Position,barBefore=bar.Creature.Position;
            Inputs.HeadTracking=false;StepPair(key,bar,1.0/240);
            CHECK(key.Creature.Target!=7&&bar.Creature.Target!=7&&std::abs(key.Creature.Position-before)<0.001&&std::abs(bar.Creature.Position-barBefore)<0.004);
            double path=AliveMath::BarPosition(barBefore,0.125,true);
            CHECK(std::abs(AliveMath::BarCoordinate(path,0.125,true)-barBefore)<1e-9);
        }
        CHECK(AliveMath::HeadPosition(0.5,1)==0.5&&AliveMath::HeadPosition(0.5,0.2)==0.5);
        for(double bad:{-0.1,0.0,1.1,(double)NAN,(double)INFINITY}) CHECK(AliveMath::HeadPosition(0.5,bad)==-1);
        for(double bad:{-0.1,1.1,(double)NAN,(double)INFINITY}) CHECK(AliveMath::HeadPosition(bad,0.2)==-1);
        AliveHeadX=-1;AliveHeadW=0.2;
    } else if(!std::strcmp(scenario,"head-controller")) {
        for(double speed:{0.25,1.0,8.0}) for(int side:{0,1}) for(double momentum:{-0.18,0.0,0.18}) {
            AliveAgent a;a.Mode=2;a.Target=7;a.Position=0.5;a.Goal=side?1:0;a.Velocity=momentum;
            double oldVelocity=momentum,step=speed/120.0;
            for(int i=0;i<120*70/speed;i++) {
                double old=a.Position;a.Steer(step,false,0.18);
                CHECK(a.Position>=0&&a.Position<=1&&std::abs(a.Velocity)<=0.18);
                CHECK(std::abs(a.Position-old)<=0.18*step+1e-12);
                CHECK(std::abs(a.Velocity-oldVelocity)<=0.45*step+1e-12||a.Position==a.Goal);
                CHECK(side?a.Position<=a.Goal:a.Position>=a.Goal);oldVelocity=a.Velocity;
            }
            CHECK(std::abs(a.Position-a.Goal)<1e-7&&std::abs(a.Velocity)<1e-7);
            // No integral memory at a saturated edge: reverse and move back
            // promptly instead of waiting for a wound-up controller to unwind.
            a.Goal=side?0:1;double start=a.Position;
            for(int i=0;i<120/speed;i++) a.Steer(step,false,0.18);
            CHECK(side?a.Position<start-0.1:a.Position>start+0.1);
            a.Position=a.Goal=0.5;a.Velocity=0.18;a.Steer(step,false,0.18);CHECK(a.Position==0.5&&a.Velocity==0);
            a.Position=0.49999;a.Goal=0.5;a.Velocity=0.18;a.Steer(step,false,0.18);CHECK(a.Position==0.5&&a.Velocity==0);
            a.Mode=0;a.Target=0;a.Position=a.Goal=side?1:0;a.Velocity=0;
            double held=a.Position;a.Steer(step,false,0.18);CHECK(a.Position==held); // no inset snap on revoke
            a.Goal=0.5;a.Steer(step,false,0.18);CHECK(std::abs(a.Position-held)<=0.18*step);
            a.Reset();CHECK(a.Velocity==0&&a.Target==0&&a.Position==0.5);
        }
        AliveAgent brake;brake.Mode=2;brake.Target=7;brake.Position=0.49;brake.Goal=0.5;brake.Velocity=0.02;
        brake.Steer(1.0/120,false,0.18);CHECK(brake.Velocity<0.02&&brake.Position<0.5); // brake BEFORE arrival
        // Reversal while travelling: bounded braking, then a single direction
        // change. Detector jitter is filtered without differentiated target kick.
        AliveAgent a;a.Mode=2;a.Target=7;a.Position=0.6;a.Goal=0.1;a.Velocity=0.18;double peak=a.Position;
        for(int i=0;i<120*12;i++) {a.Steer(1.0/120,false,0.18);peak=std::max(peak,a.Position);CHECK(a.Position>=0.1);}
        CHECK(peak<0.64&&std::abs(a.Position-0.1)<0.0001);
        a.Position=a.Goal=0.5;a.Velocity=0;
        for(int i=0;i<120*5;i++) {a.Goal=0.5+(i%2?0.004:-0.004);a.Steer(1.0/120,false,0.18);CHECK(std::abs(a.Position-0.5)<0.0005);}
    } else if(!std::strcmp(scenario,"head-memory")) {
        AliveAgent a;Advance(a,60,2,0,0,0,0,0,0,0,0,1,false,0,8,false,true,0.1);
        CHECK(a.Target==7&&a.Interest>0.8);double goal=a.Goal;
        Advance(a,60,1,0,0,0,0,0,0,0,0,1,false,0,8,false,true,-1);
        CHECK(a.Target==7&&a.TargetAge>0.99&&a.Goal==goal&&a.Reason==4);
        Advance(a,60,2.1,0,0,0,0,0,0,0,0,1,false,0,8,false,true,-1);CHECK(a.Target!=7);
        for(bool camera:{false,true}) for(bool head:{false,true}) {
            AliveAgent fresh;Advance(fresh,5,2,0,0,0,0,0,0,0,0,1,false,0,camera?8:0,false,head,0.1);
            CHECK((fresh.Target==7)==(camera&&head));
        }
        AliveAgent revoked;Advance(revoked,60,2,0,0,0,0,0,0,0,0,1,false,0,8,false,true,0.1);
        revoked.Advance(0.001,1,false,0,0,0,0,0,0,0,0,0,8,false,false,0.1);
        CHECK(revoked.Target==0&&revoked.Interest==0&&revoked.LastEvent==11);
        for(double invalid:{-1.0,1.01,(double)NAN,(double)INFINITY}) {
            AliveAgent bad;Advance(bad,60,2,0,0,0,0,0,0,0,0,1,false,0,8,false,true,invalid);CHECK(bad.Target!=7);
        }
        AliveAgent sound;Advance(sound,60,2,0,0,0,0,0,0,0,0,1,false,0,10,false,true,0.1);
        Advance(sound,60,0.5,0,0,1,0,0,0,0,0,1,false,0,10,false,true,0.1);CHECK(sound.Target==2&&sound.Mode==3&&sound.LastEvent==13);
        AliveAgent sleeper;sleeper.Energy=0.2;
        for(int i=0;i<1000&&sleeper.SleepStage==0;i++) Advance(sleeper,5,0.2,0,0,0,0,0,0,0,0,1,false,1,8,false,true,0.1);
        CHECK(sleeper.SleepStage==1);Advance(sleeper,5,18,0,0,0,0,0,0,0,0,1,false,1,8,false,true,0.1);
        CHECK(sleeper.SleepStage==2&&sleeper.sleepBackground[7]==0.7);
        AliveAgent tired;Advance(tired,5,100,0,0,0,0,0,0,0,0,1,false,0,8,false,true,0.1);
        CHECK(tired.habit[7]>0.9&&tired.Target!=7);tired.Reset();CHECK(tired.habit[7]==0&&!tired.SampleHead);
    } else if(!std::strcmp(scenario,"head-trace")) {
        Inputs.HeadTracking=Inputs.Camera=true;Inputs.CameraMirror=false;
        Zone gr=ShapeZone();Groups[0]=&gr;Groups[1]=nullptr;StepGroup(gr,0,0.1);
        AliveHeadState=3;AliveHeadX=0.2;AliveHeadY=0.4;AliveHeadW=0.2;AliveHeadH=0.3;AliveHeadCount=1;AliveHeadAge=250;
        unsigned char bytes[ALIVE_TRACE_LENGTH];int length=0;WriteAliveTrace(bytes,length);AliveTrace decoded;
        CHECK(ParseAliveTrace((const char*)bytes,length,&decoded));
        CHECK(decoded.headTracking==1&&decoded.cameraMirror==0&&decoded.headState==3&&decoded.headX==200&&decoded.headY==400&&decoded.headW==200&&decoded.headH==300&&decoded.headCount==1&&decoded.headAge==250);
        Inputs.HeadTracking=false;length=0;WriteAliveTrace(bytes,length);CHECK(ParseAliveTrace((const char*)bytes,length,&decoded));
        CHECK(decoded.headState==0&&decoded.headX==0&&decoded.headY==0&&decoded.headW==0&&decoded.headH==0&&decoded.headCount==0&&decoded.headAge==1000);
        CHECK((decoded.group[0].flags&1)==0);
    } else if(!std::strcmp(scenario,"shared-selection")) {
        for(int rate:{5,60,144,240}) for(int owner=0;owner<2;owner++) {
            ResetShared();Inputs.Computer=Inputs.Camera=Inputs.HeadTracking=Inputs.Playback=Inputs.Microphone=false;
            TestSound=TestBeat=AliveHeadX=0;brainLoad=brainBattery=brainA=brainB=brainC=brainD=AliveActivity=AliveMovement=0;
            Zone key=ShapeZone(),bar=ShapeZone(12);bar.Effect="music";if(owner) {key.Effect="static";bar.Effect="alive";}
            key.Speed=0.1;bar.Speed=8;key.Reverse=bar.Reverse=key.Mirror=bar.Mirror=true;key.Loop=true;bar.Loop=false;
            key.Master=0.565;bar.Master=0.345;key.Brightness=0.77;bar.Brightness=0.23;
            double across[12]={0,0.33,0.67,1},path[12]={};for(int i=0;i<12;i++) path[i]=(11-i)/11.0;
            key.PosAcross=across;bar.PosLoop=path;
            int palette0[2]={9,17},palette1[2]={52,201};key.PalR=palette0;bar.PalR=palette1;key.Balance=palette0;bar.Balance=palette1;
            AliveAgent reference;
            for(int i=0;i<6*rate;i++) {StepPair(key,bar,1.0/rate);reference.Advance(1.0/rate,1,false,0,0,0,0,0,0,0,0,0,0);}
            CHECK(aliveSourceIndex==owner&&aliveSource==Groups[owner]&&AliveKeysMode==1&&AliveBarMode==1);
            CHECK(std::abs(aliveClock-6.0)<1e-10);
            CHECK(key.Creature.Position==bar.Creature.Position&&key.Creature.Energy==bar.Creature.Energy);
            CHECK(std::abs(key.Creature.Energy-reference.Energy)<1e-12&&std::abs(key.Creature.Position-reference.Position)<1e-12);
            CHECK(key.Creature.Boredom==bar.Creature.Boredom&&key.Creature.Engagement==bar.Creature.Engagement);
            CHECK(key.Speed==0.1&&bar.Speed==8&&key.Reverse&&bar.Mirror&&key.Loop&&!bar.Loop);
            CHECK(std::abs(key.Phase-0.6)<1e-10&&std::abs(bar.Phase-48)<1e-10);
            CHECK(key.PalR==palette0&&bar.PalR==palette1&&key.Brightness==0.77&&bar.Master==0.345);
            Zone &kv=SharedAliveView(key,0),&bv=SharedAliveView(bar,1);
            CHECK(!kv.Reverse&&!bv.Reverse&&!kv.Mirror&&!bv.Mirror&&!kv.Loop&&bv.Loop&&kv.Speed==1&&bv.Speed==1);
            CHECK(kv.PalR==Groups[owner]->PalR&&bv.PalR==kv.PalR&&kv.plR==bv.plR&&kv.Master==key.Master&&bv.Brightness==bar.Brightness);
            CHECK(kv.Pos[0]==across[0]&&kv.Pos[3]==across[3]&&bv.Pos[11]==path[11]);
            CHECK(kv.Balance==key.Balance&&bv.Balance==bar.Balance&&RenderedBalance[0]==key.Balance&&RenderedBalance[1]==bar.Balance);
            CHECK(RenderedEffect[0]&&RenderedEffect[1]&&!std::strcmp(RenderedEffect[0],"alive")&&!std::strcmp(RenderedEffect[1],"alive"));
            CHECK(RenderedPalette[0]==Groups[owner]->PalR&&RenderedPalette[1]==RenderedPalette[0]);
            CHECK(RenderedTime[0]==aliveClock&&RenderedTime[1]==aliveClock&&RenderedLoop[1]&&!RenderedLoop[0]);
            CHECK(!RenderedReverse[0]&&!RenderedReverse[1]&&!RenderedMirror[0]&&!RenderedMirror[1]);
            CHECK(RenderedMaster[0]==key.Master&&RenderedMaster[1]==bar.Master&&RenderedBrightness[0]==key.Brightness&&RenderedBrightness[1]==bar.Brightness);
            // Muting the selected Alive output cannot split/stop its lit peer.
            Groups[owner]->Brightness=0;StepPair(key,bar,0.2);
            CHECK(Groups[1-owner]->Creature.Ready&&!Groups[owner]->Creature.Ready&&aliveSourceIndex==owner);
            CHECK(GroupGlow[owner][0]==0&&GroupGlow[1-owner][0]>0);
            Groups[0]->Master=Groups[1]->Master=0;StepPair(key,bar,0.2);
            CHECK(!sharedAlive.Ready&&!key.Creature.Ready&&!bar.Creature.Ready&&aliveSource==nullptr);
            CHECK(AliveKeysMode==-1&&AliveBarMode==-1&&hearing.Level==0);
            Groups[owner]->Enabled=false;Groups[1-owner]->Master=0.5;StepPair(key,bar,0.2);
            CHECK(FindAliveSource()==-1&&aliveSource==nullptr&&!Groups[1-owner]->Creature.Ready);
        }
        ResetShared();Zone key=ShapeZone(),bar=ShapeZone(12);StepPair(key,bar,0.2);
        CHECK(aliveSourceIndex==0&&key.Creature.Ready&&bar.Creature.Ready);
        key.Master=0;StepPair(key,bar,0);CHECK(aliveSourceIndex==0&&!key.Creature.Ready&&bar.Creature.Ready);
    } else if(!std::strcmp(scenario,"shared-mapping")) {
        ResetShared();Inputs.Computer=Inputs.Playback=false;Inputs.Camera=Inputs.HeadTracking=true;Inputs.CameraMirror=false;
        Zone key=ShapeZone(),bar=ShapeZone(12);bar.Effect="static";bar.Reverse=bar.Mirror=true;bar.Loop=false;
        AliveHeadX=0.1;double old=0.5;
        for(int i=0;i<240*3;i++) {
            StepPair(key,bar,1.0/240);CHECK(std::abs(bar.Creature.Position-old)<0.004);old=bar.Creature.Position;
            CHECK(key.Creature.Mode==bar.Creature.Mode&&key.Creature.Energy==bar.Creature.Energy);
        }
        CHECK(key.Creature.Target==7&&bar.Creature.Target==7&&key.Creature.Goal<0.2&&bar.Creature.Goal>0.24&&bar.Creature.Goal<0.27);
        CHECK(bar.Creature.Velocity==key.Creature.Velocity*(1-sharedAlive.FrontFocus*0.5));
        AliveHeadX=0.9;for(int i=0;i<240*3;i++) StepPair(key,bar,1.0/240);
        CHECK(key.Creature.Goal>0.8&&bar.Creature.Goal>0.73&&bar.Creature.Goal<0.76);
        old=bar.Creature.Position;Inputs.Camera=false;StepPair(key,bar,0);CHECK(key.Creature.Target==0&&bar.Creature.Target==0&&sharedAlive.LastEvent==11);
        for(int i=0;i<240*10;i++) {StepPair(key,bar,1.0/240);CHECK(std::abs(bar.Creature.Position-old)<0.01||i==0);old=bar.Creature.Position;}
        CHECK(key.Creature.Mode==1&&bar.Creature.Mode==1&&sharedAlive.FrontFocus<0.0001);
        double energy=sharedAlive.Energy;bar.Effect="alive";key.Effect="static";StepPair(key,bar,0.2);
        CHECK(aliveSourceIndex==1&&key.Creature.Mode==bar.Creature.Mode&&sharedAlive.Energy<energy&&sharedAlive.Energy>energy-0.001);
    } else if(!std::strcmp(scenario,"playing")) {
        AliveAgent a;int visited=0,stationary=0;double travel=0,old=a.Position;
        for(int second=0;second<60;second++) {
            Advance(a,240,1);travel+=std::abs(a.Position-old);stationary+=std::abs(a.Position-old)<0.006;old=a.Position;
            visited|=1<<std::min(3,(int)(a.Position*4));
            if(second) CHECK(a.Mode==1&&a.Target==0&&a.Goal!=0.5);
            CHECK(a.Boredom>=0&&a.Boredom<=1&&a.Engagement>0&&a.Engagement<=1);
        }
        CHECK(visited==15&&travel>3.0&&stationary<15&&a.Energy<0.75);
        AliveAgent load;Advance(load,60,10,0.24,0.95);CHECK(load.Mode==1&&load.Target==0);
    } else if(!std::strcmp(scenario,"hearing")) {
        for(double background:{0.0,0.04,0.12,0.18}) {
            AliveHearing h;for(int i=0;i<2400;i++) h.Advance(0.05,background,0,true);
            CHECK(h.Level==0&&h.Rhythm==0&&h.Startle==0);
            if(background>=0.12) CHECK(h.Floor>0.1&&h.Floor<=0.20);
        }
        AliveHearing h;h.Advance(0.05,0.95,0,true);CHECK(h.Level==0&&h.Startle==0);
        h.Advance(0.2,0.04,0,true);CHECK(h.Level==0&&h.Startle==0);
        for(int i=0;i<10;i++) {h.Advance(0.05,0.4,0,true);}CHECK(h.Level>0.5&&h.Startle==0);
        h.Advance(1.5,0,0,true);CHECK(h.Level<0.1);
        h.Reset();h.Advance(0.1,0.95,0,true);CHECK(h.Startle>0.9&&h.Level>0);
        h.Advance(0.2,0.04,0,true);h.Advance(0.1,0.95,0,true);CHECK(h.Startle<0.9); // new event inside holdoff
        h.Advance(1,0.95,0,true);double startled=h.Startle;CHECK(startled<0.5);
        h.Advance(1,0.95,0,true);CHECK(h.Startle<startled);
        for(int i=0;i<160;i++) {h.Advance(0.05,0.95,0,true);CHECK(h.Startle==0);} // held loudness never retriggers
        h.Advance(0.1,0.04,0,true);h.Advance(0.1,0.95,0,true);CHECK(h.Startle>0.9); // a new loud event can
        h.Advance(0,0.95,1,false);CHECK(h.Level==0&&h.Startle==0&&h.Rhythm==0&&h.Pulse==0&&h.Floor==0.035);
        for(double dt:{-1.0,0.0,2.0,(double)NAN,(double)INFINITY}) h.Advance(dt,1,1,true);
        CHECK(h.Level==0&&h.Startle==0&&h.Rhythm==0);
        h.Advance(1,NAN,INFINITY,true);CHECK(h.Level==0&&std::isfinite(h.Floor));
        h.Advance(0.5,0.4,0,true);CHECK(h.Level>0.5&&std::isfinite(h.Level));
    } else if(!std::strcmp(scenario,"rhythm")) {
        double reference[4]={};int r=0;
        for(int rate:{5,60,144,240}) {
            AliveHearing h;
            // Segment boundaries align across rates; material alternates a
            // meaningful beat and a low bed, not a semantic "music" label.
            for(int beat=0;beat<18;beat++) for(int half=0;half<2;half++) for(int i=0;i<(int)std::ceil(rate*0.2);i++) h.Advance(std::min(1.0/rate,0.2-i/(double)rate),half?0.04:0.5,half?0:1,true);
            CHECK(h.Rhythm>0.4&&h.Level>0.2);
            double got[]={h.Level,h.Rhythm,h.Startle,h.Pulse};for(int i=0;i<4;i++) {if(!r) reference[i]=got[i];else CHECK(std::abs(reference[i]-got[i])<1e-12);}r++;
            for(int i=0;i<3;i++) h.Advance(1.5,0,0,true);
            CHECK(h.Rhythm==0&&h.Pulse==0&&h.Level<0.01);
        }
        AliveHearing irregular;double lengths[]={0.25,0.9,0.4,1.4,0.6,0.3,1.0};
        for(int j=0;j<28;j++) {
            irregular.Advance(0.05,0.5,1,true);
            int count=(int)(lengths[j%7]/0.05);for(int i=0;i<count;i++) irregular.Advance(0.05,0.04,0,true);
        }
        CHECK(irregular.Rhythm<0.15&&irregular.Startle==0);
        for(double noise:{0.0,0.05}) {
            AliveHearing tiny;for(int beat=0;beat<18;beat++) {tiny.Advance(0.2,noise,1,true);tiny.Advance(0.2,noise,0,true);}
            CHECK(tiny.Rhythm==0&&tiny.Level==0);
        }
        AliveHearing sparse;for(int j=0;j<20;j++) {sparse.Advance(0.05,0.5,1,true);for(int i=0;i<40;i++) sparse.Advance(0.05,0.04,0,true);}
        CHECK(sparse.Rhythm==0&&sparse.Level<0.01);
    } else if(!std::strcmp(scenario,"noise-rest")) {
        for(int noisy=0;noisy<2;noisy++) {
            ResetShared();Inputs.Computer=Inputs.Camera=Inputs.HeadTracking=false;Inputs.Playback=true;
            brainA=brainB=brainC=brainD=brainLoad=brainBattery=AliveActivity=AliveMovement=0;AliveHeadX=-1;
            Zone key=ShapeZone(),bar=ShapeZone(12);bar.Effect="static";
            sharedAlive.awakeAge=200;sharedAlive.Energy=0.2;TestSound=noisy?0.6:0.12;
            for(int i=0;i<5*65;i++) StepPair(key,bar,0.2);
            if(noisy) CHECK(sharedAlive.SleepStage==0&&sharedAlive.Energy<0.3&&AliveSound>0.5);
            else {
                CHECK(sharedAlive.SleepStage==3&&sharedAlive.Energy>0.3&&AliveSound==0);
                TestSound=0.95;for(int i=0;i<5*3;i++) StepPair(key,bar,0.2);
                CHECK(sharedAlive.SleepStage==4&&sharedAlive.LastEvent==9&&sharedAlive.Energy<0.6);
            }
        }
        TestSound=0;
    } else if(!std::strcmp(scenario,"listening")) {
        AliveAgent calm,rhythm,startle;
        for(int i=0;i<240*4;i++) {
            calm.Advance(1.0/240,1,false,0,0,0.65,0,0,0,0,0,0,2,false,false,-1,0,0,0);
            rhythm.Advance(1.0/240,1,false,0,0,0.65,0,0,0,0,0,0,2,false,false,-1,1,0,1);
            startle.Advance(1.0/240,1,false,0,0,0.95,0,0,0,0,0,0,2,false,false,-1,0,1,0);
        }
        CHECK(calm.Mode==3&&calm.ListeningStyle==0&&calm.Pace<0.25&&calm.Split<0.3&&calm.Goal==0.5);
        CHECK(rhythm.Mode==3&&rhythm.ListeningStyle==1&&rhythm.Pace>0.6&&rhythm.Split>0.5&&rhythm.SoundPulse==1);
        CHECK(startle.Mode==3&&startle.ListeningStyle==2&&startle.Split<0.1&&startle.Pace<0.2&&startle.Goal==0.5);
        CHECK(rhythm.Engagement>calm.Engagement+0.2&&calm.Engagement>0.45&&calm.Engagement<0.8&&startle.Energy<0.78);
        startle.Advance(0,1,false,0,0,1,0,0,0,0,0,0,0,false,false,-1,1,1,1);
        CHECK(startle.Target==0&&startle.SampleMask==-1&&startle.SoundRhythm==0&&startle.Startle==0&&startle.SoundPulse==0&&startle.ListeningStyle==0);
        rhythm.Advance(0,1,false,0,0,0,0,0,0,0,0,0,2,false,false,-1,0,0,0);
        CHECK(rhythm.SoundRhythm==0&&rhythm.Startle==0&&rhythm.SoundPulse==0&&rhythm.ListeningStyle==0);
        rhythm.Advance(0,1,false,0,0,0,0,0,0,0,0,0,2,false,false,-1,0,1,0);CHECK(rhythm.ListeningStyle==2);
        rhythm.Advance(0,1,false,0,0,0,0,0,0,0,0,0,2,false,false,-1,1,0,1);CHECK(rhythm.ListeningStyle==1);
    } else if(!std::strcmp(scenario,"listening-render")) {
        Zone gr=ShapeZone(12);gr.Loop=true;gr.Creature.Ready=true;gr.Creature.Position=0.42;gr.Creature.Mode=3;gr.Creature.Blend=0.85;gr.Creature.Split=0.2;
        RenderGroup(gr,4.0,0);double calmPalette[12],calmGlow[12];std::memcpy(calmPalette,TestPalette,sizeof(calmPalette));std::memcpy(calmGlow,TestGlow,sizeof(calmGlow));
        gr.Creature.SoundRhythm=gr.Creature.SoundPulse=1;RenderGroup(gr,4.0,0);double changed=0;
        for(int i=0;i<12;i++) {
            double delta=std::abs(TestPalette[i]-calmPalette[i]);CHECK(delta>0.02&&delta<0.14);
            CHECK(TestGlow[i]>0&&TestGlow[i]<=1);changed+=std::abs(TestGlow[i]-calmGlow[i]);
        }
        CHECK(changed>0.01&&gr.Creature.Position==0.42&&gr.Creature.Goal==0.5);
    } else if(!std::strcmp(scenario,"computer-render")) {
        Zone gr=ShapeZone(12);gr.Creature.Ready=true;gr.Creature.Blend=0;
        TestColour[0]=0;TestColour[1]=0.5;TestColour[2]=1;
        RenderGroup(gr,0,0);double cool[12];std::copy(TestGlow,TestGlow+12,cool);
        gr.Creature.ComputerPressure=1;RenderGroup(gr,0,0);
        for(int i=0;i<12;i++) {
            CHECK(std::abs(TestRGB[i][0]-0.28)<1e-12&&std::abs(TestRGB[i][1]-0.4104)<1e-12&&std::abs(TestRGB[i][2]-0.7424)<1e-12);
            CHECK(std::abs(TestGlow[i]/cool[i]-AliveMath::PressureShimmer(1,0,AlivePosOf(gr,i,Inputs.BarFront)))<1e-12);
        }
        gr.Creature.ComputerPressure=0;RenderGroup(gr,0,0);
        for(int i=0;i<12;i++)CHECK(TestRGB[i][0]==0&&TestRGB[i][1]==0.5&&TestRGB[i][2]==1&&TestGlow[i]==cool[i]);
        TestColour[0]=TestColour[1]=TestColour[2]=0;gr.Creature.ComputerPressure=1;RenderGroup(gr,3,0);
        for(int i=0;i<12;i++)for(double channel:TestRGB[i])CHECK(channel==0);
        gr.Creature.Blend=0.85;gr.Creature.Position=0.4;gr.Creature.ComputerPressure=0;
        double body=AliveBody(gr,0.33,2);gr.Creature.ComputerPressure=1;
        CHECK(std::abs(AliveBody(gr,0.33,2)-body)>0.001);
        AliveAgent copy;copy.CopyFrom(gr.Creature,false);CHECK(copy.ComputerPressure==1);
        ResetShared();brainLoad=0.95;Zone keys=ShapeZone(),bar=ShapeZone(12);
        for(int i=0;i<600;i++)StepPair(keys,bar,1.0/60);
        CHECK(keys.Creature.ComputerPressure>0.8&&keys.Creature.ComputerPressure==bar.Creature.ComputerPressure);
    } else if(!std::strcmp(scenario,"gpu-counters")) {
        GpuCases();
    } else if(!std::strcmp(scenario,"pressure-shimmer")) {
        double minimum=1;
        for(int rate:{5,60,144,240}) for(int i=0;i<rate*60;i++) for(double p:{0.0,0.3,1.0}) {
            double t=i/(double)rate,u=(i%13)/12.0,v=AliveMath::PressureShimmer(p,t,u);
            CHECK(v>=1-p*0.035-1e-12&&v<=1&&AliveMath::PressureShimmer(0,t,u)==1);
            minimum=std::min(minimum,v);
            CHECK(std::abs(v-AliveMath::PressureShimmer(p,t+0.001,u))<0.00014);
        }
        CHECK(minimum<0.966);
    } else if(!std::strcmp(scenario,"computer-load")) {
        CHECK(AliveMath::ComputerLoad(0.2,0,0.9,0)==0.9);
        CHECK(AliveMath::ComputerLoad(0.8,0,0.9,0)==0.9);
        CHECK(AliveMath::ComputerLoad(0.8,3,0.9,3)==0.9);
        CHECK(AliveMath::ComputerLoad(0.2,0,0.9,3.01)==0.2);
        CHECK(AliveMath::ComputerLoad(0.8,3.01,0.4,0)==0.4);
        for(double age:{-1.0,3.01,(double)NAN,(double)INFINITY}) CHECK(AliveMath::ComputerLoad(1,age,1,age)==0);
        CHECK(AliveMath::ComputerLoad(NAN,0,INFINITY,0)==0);
        CHECK(AliveMath::ComputerLoad(2,0,0,0)==1);
    } else if(!std::strcmp(scenario,"computer-pressure")) {
        for(int rate:{5,60,144,240}) {
            AliveAgent agent,quiet;Advance(agent,rate,10,0,0.95,0,0,0,0,0,0,1,false,0,1);
            CHECK(std::abs(agent.ComputerPressure-(1-std::exp(-10.0/6)))<1e-10);
            double p=agent.ComputerPressure;Advance(agent,rate,18,0,0,0,0,0,0,0,0,1,false,0,1);
            CHECK(std::abs(agent.ComputerPressure-p/std::exp(1.0))<1e-10);
            Advance(quiet,rate,120,0,0.3,0,0,0,0,0,0,1,false,0,1);CHECK(quiet.ComputerPressure==0);
            Advance(quiet,rate,0.05,0,1,0,0,0,0,0,0,1,false,0,1);CHECK(quiet.ComputerPressure<0.009);
            agent.Advance(0,1,false,1,1,0,0,0,0,0,0,0,0);CHECK(agent.ComputerPressure==0);
            agent.ComputerPressure=0.8;agent.Reset();CHECK(agent.ComputerPressure==0);
        }
        AliveAgent exact;exact.Mode=1;exact.ticks=1;exact.previousMask=1;exact.ComputerPressure=1;
        exact.wantPace=exact.Pace=0.2;exact.wantSplit=exact.Split=0.3;
        exact.Advance(5.0/120,1,false,0,0.95,0,0,0,0,0,0,0,1);
        CHECK(exact.wantPace==0.2&&exact.wantSplit==0.3);
        CHECK(std::abs(exact.Pace-(0.2+0.35*(1-std::exp(-5.0/120))))<1e-12);
        CHECK(std::abs(exact.Split-(0.3+0.12*(1-std::exp(-5.0/120))))<1e-12);
    } else if(!std::strcmp(scenario,"interest-renewal")) {
        for(int rate:{5,60,144,240}) {
            AliveAgent still;
            for(int i=0;i<rate*20;i++)still.Advance(1.0/rate,1,false,0,0,0,0,0,0,0,0,0,8,false,true,0.5);
            CHECK(still.Mode==2&&still.Engagement>0.3&&still.Engagement<0.6);
            AliveAgent renewed=still;double energy=renewed.Energy;
            for(int i=0;i<rate*2;i++) {
                still.Advance(1.0/rate,1,false,0,0,0,0,0,0,0,0,0,8,false,true,0.5);
                renewed.Advance(1.0/rate,1,false,0,0,0,0,0,0,0,0,0,8,false,true,i<rate?0.2:0.8);
            }
            CHECK(renewed.Engagement>still.Engagement+0.10&&renewed.Interest>still.Interest+0.15);
            CHECK(renewed.Energy<=energy&&renewed.Target==7&&renewed.SleepStage==0);
        }
        AliveAgent spent;Advance(spent,60,2,0,0,0,0.65);
        spent.Interest=0.1;spent.CommitLeft=0;spent.age=30;spent.eventLevel[2]=1;spent.ticks=0;
        Advance(spent,60,0.05,0,0,1,0.65);
        CHECK(spent.Mode==3&&spent.Target==2&&spent.LastEvent==13);
        AliveAgent playing;Advance(playing,60,60);
        CHECK(playing.Mode==1&&playing.Boredom>0.6&&playing.Engagement<0.5&&playing.Energy>0.5);
    } else if(!std::strcmp(scenario,"interest-budget")) {
        double reference=-1;
        for(int rate:{5,60,144,240}) {
            AliveAgent agent;double early=0,late=0,changed=-1;bool tracked=false;
            for(int i=0;i<rate*180;i++) {
                double t=(i+1)/(double)rate,x=((i/rate)%2)?0.2:0.8;
                agent.Advance(1.0/rate,1,false,0,0,0,0,0,0,0,0,0,8,false,true,x);
                if(agent.Mode==2) tracked=true;
                if(i==rate*5-1) early=agent.Engagement;
                if(i==rate*100-1) late=agent.Engagement;
                if(tracked&&agent.Mode==1) {changed=t;break;}
            }
            CHECK(early>0.45&&late<early-0.2&&changed>30&&changed<180);
            CHECK(agent.Energy>0.5&&agent.SleepStage==0&&agent.LastEvent==3);
            if(reference<0) reference=changed;else CHECK(std::abs(reference-changed)<0.22);
        }
    } else if(!std::strcmp(scenario,"reset")) {
        AliveAgent agent;Advance(agent,60,10,0,0,0,0.8);double before=agent.Position;
        for(double dt:{0.0,-1.0,2.0,(double)NAN,(double)INFINITY}) agent.Advance(dt,1,false,0,0,0,0,0,0,0,0);
        CHECK(agent.Position==before);
        for(double speed:{0.0,-1.0,(double)NAN,(double)INFINITY}) agent.Advance(0.2,speed,false,0,0,0,0,0,0,0,0);
        CHECK(agent.Position==before);
        agent.Reset();CHECK(!agent.Ready&&agent.Mode==0&&agent.Position==0.5&&agent.Goal==0.5&&agent.Velocity==0&&agent.Blend==0);
        for(double v:agent.input) CHECK(v==0);
        for(double v:agent.hidden) CHECK(v==0);
        for(double v:agent.output) CHECK(v==0);
        AliveAgent other;Advance(agent,60,20);Advance(other,5,20);CHECK(std::abs(agent.Position-other.Position)<1e-11);
        // Finite extreme speed is bounded work, not an unbounded catch-up loop.
        agent.Advance(1,1e300,false,0,0,0,0,0,0,0,0);CHECK(std::isfinite(agent.Position));
    } else CHECK(false);
    std::printf("Lighting Alive policy %s passed\n",scenario);return 0;
}
