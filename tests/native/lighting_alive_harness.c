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
typedef struct {bool Computer,Playback,Microphone,Camera,AutoBrightness,CameraMirror;int Floor,Ceiling,Dark,Bright;} AliveOptions;
typedef struct {bool Enabled;double Master,Brightness;const char *Effect;} Zone;
typedef struct {double Light,A,B,C,D,Stamp;} RoomSample;
typedef struct {RoomSample *Latest;} RoomCamera;
typedef struct {bool Ok,SignalFresh;float Level;} AudioCap;
typedef struct {bool OnAc;int Battery;float Cpu,IdleSeconds;} SysInfo;
static AliveOptions Inputs;
static Zone Groups[2];
static int GroupCount=2,AliveMood;
static RoomCamera *Camera;
static AudioCap *Audio,*Microphone;
static SysInfo *Sys;
static double RoomFactor=1,roomTarget=1,roomLight,aliveEnergy=0.15,motionA,motionB,motionC,motionD,TestClock;
static double AliveActivity,AliveSound,AliveMovement;
#include "lighting_alive_tick_subject.h"
#include "lighting_alive_glow_subject.h"
static void Advance(int rate,double seconds) {
    int count=(int)ceil(rate*seconds);
    for(int i=0;i<count;i++) {
        double dt=fmin(1.0/rate,seconds-i/(double)rate);
        TestClock+=dt;
        if(Camera&&Camera->Latest) Camera->Latest->Stamp=TestClock;
        TickInputs(dt);
    }
}
static void TickFixture(void) {
    Inputs=(AliveOptions){false,true,true,true,true,true,30,100,100,800};
    Groups[0]=(Zone){true,0.565,0.77,"alive"};Groups[1]=(Zone){true,0.565,0.23,"gradient"};
    RoomFactor=roomTarget=1;roomLight=motionA=motionB=motionC=motionD=0;aliveEnergy=0.15;TestClock=100;AliveMood=0;
    Camera=NULL;Audio=Microphone=NULL;Sys=NULL;AliveActivity=AliveSound=AliveMovement=0;
}

int main(int argc,char **argv) {
    CHECK(argc==2);scenario=argv[1];
    if(!strcmp(scenario,"room")) {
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
            for(int n=0;n<rate*10;n++) {TestClock+=1.0/rate;sample.Stamp=TestClock;TickInputs(1.0/rate);}
            CHECK(fabs(RoomFactor-(0.3+0.7*exp(-2)))<1e-12&&AliveMood==3);
            CHECK(fabs(motionA-(1-exp(-10/0.12)))<1e-12&&motionB==0);
            CHECK(Groups[0].Master==0.565&&Groups[1].Master==0.565&&Groups[0].Brightness==0.77&&Groups[1].Brightness==0.23);
            double before=RoomFactor;sample.Stamp=TestClock-3;playback.SignalFresh=mic.SignalFresh=false;TickInputs(0.1);
            CHECK(RoomFactor>before&&AliveMood==0&&AliveSound==0&&AliveMovement==0);
            before=RoomFactor;sample.Stamp=TestClock+10;TickInputs(0.1);CHECK(RoomFactor>before&&AliveMovement==0);
            Inputs.Camera=false;TickInputs(0.1);CHECK(RoomFactor==1);
            Inputs.Camera=true;Camera=NULL;TickInputs(0.1);CHECK(RoomFactor==1);
            Camera=&camera;sample.Stamp=TestClock;Groups[0].Master=Groups[1].Master=0;TickInputs(0.1);CHECK(RoomFactor==1&&AliveMood==0);
            Groups[0].Master=0.565;Groups[0].Effect="static";Inputs.AutoBrightness=false;TickInputs(0.1);CHECK(RoomFactor==1&&AliveMood==0);
            Inputs.AutoBrightness=true;TickInputs(0.1);CHECK(RoomFactor<1); /* independent of Alive */
            Inputs.AutoBrightness=false;TickInputs(0.1);CHECK(RoomFactor==1); /* exact manual path */
        }
        TickFixture();Inputs.AutoBrightness=Inputs.Camera=Inputs.Playback=Inputs.Microphone=false;
        RoomSample sample={0.8,1,0,0,0,100};RoomCamera camera={&sample};Camera=&camera;
        AudioCap signal={true,true,0.9f};Audio=Microphone=&signal;
        TickInputs(0.1);CHECK(AliveMood==0&&motionA==0&&RoomFactor==1);
        Inputs.Microphone=true;signal.SignalFresh=false;TickInputs(0.1);CHECK(AliveMood==0);
        signal.SignalFresh=true;TickInputs(0.1);CHECK(AliveMood==3);
        Microphone=NULL;TickInputs(0.1);CHECK(AliveMood==0);
        Inputs.Microphone=false;Inputs.Playback=true;TickInputs(0.1);CHECK(AliveMood==3);
        Inputs.Playback=false;Inputs.Camera=true;TickInputs(0.1);CHECK(motionA>0);
    } else if(!strcmp(scenario,"response-computer")) {
        const int rates[]={5,60,144,240};
        for(unsigned n=0;n<sizeof(rates)/sizeof(rates[0]);n++) {
            TickFixture();Inputs=(AliveOptions){true,false,false,false,false,true,30,100,100,800};
            SysInfo sys={true,80,0.1f,60};Sys=&sys;int rate=rates[n];
            Advance(rate,10);double rest=RenderGlow(aliveEnergy,0,0);
            sys.IdleSeconds=0.15f;Advance(rate,0.4);double active=RenderGlow(aliveEnergy,0,0);
            printf("computer %d Hz resting %.6f -> active %.6f (%.3fx)\n",rate,rest,active,active/rest);
            CHECK(active/rest>1.30); /* held activity must stand out within 400ms */
            sys.IdleSeconds=5;Advance(rate,4);CHECK(RenderGlow(aliveEnergy,0,0)/rest<1.10);
            sys.Cpu=1;Advance(rate,0.4);CHECK(RenderGlow(aliveEnergy,0,0)/rest>1.15);
            CHECK(Groups[0].Master==0.565&&Groups[1].Brightness==0.23&&RoomFactor==1);
        }
    } else if(!strcmp(scenario,"response-sound")) {
        const int rates[]={5,60,144,240};
        for(unsigned n=0;n<sizeof(rates)/sizeof(rates[0]);n++) {
            TickFixture();Inputs=(AliveOptions){false,false,true,false,false,true,30,100,100,800};
            AudioCap mic={true,true,0};Microphone=&mic;int rate=rates[n];Advance(rate,10);
            double rest=RenderGlow(aliveEnergy,0,0);mic.Level=0.08f;Advance(rate,0.4);
            double active=RenderGlow(aliveEnergy,0,0);
            printf("sound %d Hz quiet %.6f -> ordinary %.6f (%.3fx)\n",rate,rest,active,active/rest);
            CHECK(active/rest>1.25&&AliveSound>0.5&&AliveActivity==0&&AliveMovement==0); /* Level=.08 is not near full scale */
            mic.SignalFresh=false;Advance(rate,4);CHECK(RenderGlow(aliveEnergy,0,0)/rest<1.10&&AliveSound==0);
            CHECK(mic.Level==0.08f&&RoomFactor==1); /* never change shared music analysis */
        }
    } else if(!strcmp(scenario,"response-movement")) {
        const int rates[]={5,60,144,240};
        for(unsigned n=0;n<sizeof(rates)/sizeof(rates[0]);n++) {
            TickFixture();Inputs=(AliveOptions){false,false,false,true,false,false,30,100,100,800};
            RoomSample sample={0.5,0,0,0,0,100};RoomCamera camera={&sample};Camera=&camera;
            int rate=rates[n];Advance(rate,10);double rest=RenderGlow(aliveEnergy,0,0);
            sample.A=0.02;Advance(rate,0.4);
            double left=RenderAlive(0,0),right=RenderAlive(1,0);
            printf("movement %d Hz left %.6f right %.6f (%.3fx local)\n",rate,left,right,left/right);
            CHECK(left/rest>1.35&&left/right>1.30&&AliveMovement>0.4&&AliveSound==0&&AliveActivity==0);
            Inputs.CameraMirror=true;CHECK(fabs(RenderAlive(1,0)-left)<1e-12);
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
            TickFixture();Inputs=(AliveOptions){true,false,false,false,false,true,30,100,100,800};
            SysInfo sys={true,80,0.1f,60};Sys=&sys;Advance(rates[n],10);
            sys.IdleSeconds=0.15f;Advance(rates[n],0.4);double up=RenderAlive(0,0);
            CHECK(AliveActivity>0.5&&AliveSound==0&&AliveMovement==0);
            sys.IdleSeconds=5;Advance(rates[n],0.4);double down=RenderAlive(0,0);
            if(n==0) {upRef=up;downRef=down;}
            CHECK(fabs(up-upRef)<1e-10&&fabs(down-downRef)<1e-10);
            Inputs.Computer=false;TickInputs(0.1);CHECK(AliveActivity==0);
            Groups[0].Effect="gradient";TickInputs(0.1);
            CHECK(AliveActivity==0&&AliveSound==0&&AliveMovement==0&&aliveEnergy==0.15);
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
