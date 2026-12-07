/* Real Frame, PosOf, Hsv and rainbow render branch with recording lamp sinks.
   Clock/overlay/live I/O are synthetic. No renderer/phase formula is duplicated. */
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
typedef struct {bool Ready;int Mode;} AliveAgent;
typedef struct {
    AliveAgent Creature;const char *Effect,*Name;double Master,Brightness;bool Reverse,Loop;
    bool Enabled, Mirror;
    double Phase, Speed, Dir, XfadeLeft, XfadeTotal;
    int N, oldCount;
    double *oldR,*oldG,*oldB,*oldGain,*oldW;
    double Pos[4], rgb[4][3];
} Zone;
static const char *scenario;
#define CHECK(c) do { if(!(c)) { fprintf(stderr,"%s line %d: %s\n",scenario,__LINE__,#c);exit(1); } } while(0)
static int Fps=60,OverlayMode,GroupCount=2,AliveKeysMode=-1,AliveBarMode=-1;
static double Now,OverlayUntil;
static Zone zones[2],*Groups[2]={&zones[0],&zones[1]};
static void CreatureReset(AliveAgent *agent) {agent->Ready=false;agent->Mode=0;}
static Zone *aliveSource;
static double aliveClock;
static void AdvanceAlive(double dt) {
    (void)dt;
    for(int z=0;z<GroupCount;z++) {CHECK(strcmp(Groups[z]->Effect,"alive"));CreatureReset(&Groups[z]->Creature);}
}
static Zone *SharedAliveView(Zone *gr,int z) {(void)z;CHECK(false);return gr;}
// Rainbow-only fixture: fail closed if a Face Tracking renderer is reached.
// The policy fixture and C# replay execute its real controller/view/shader.
static void AdvanceFaceTracking(double dt) {(void)dt;}
static Zone *FaceTrackingView(Zone *gr,int z) {(void)z;CHECK(false);return gr;}
static void ApplyLive(void) { }
static void TickInputs(double dt) { (void)dt; }
static void TickHeadInputs(void) {}
static void DrawBattery(Zone *gr) { (void)gr;CHECK(false); }
static void DrawCpu(Zone *gr) { (void)gr;CHECK(false); }
static void SetZoneG(Zone *gr,int i,double r,double g,double b) { gr->rgb[i][0]=r;gr->rgb[i][1]=g;gr->rgb[i][2]=b; }
static void RenderGroup(Zone *gr,double t,double dt);
#include "lighting_motion_subject.h"
static void Fixture(void) {
    memset(zones,0,sizeof(zones));
    for(int z=0;z<2;z++) {
        Zone *gr=&zones[z];gr->Enabled=true;gr->N=4;
        gr->Effect="rainbow";gr->Name=z==0?"kbd":"bar";gr->Master=0.565;gr->Brightness=0.77;
        gr->Speed=z?1.75:0.5;gr->Phase=z?0.713:0.137;gr->Dir=z?-1:1;gr->Mirror=z!=0;
        for(int i=0;i<4;i++) gr->Pos[i]=i/3.0;
    }
}
static void At(double now,double dt) {
    Frame(now,dt);
    CHECK(fabs(zones[0].Phase-(0.137+now*0.5))<1e-10);
    CHECK(fabs(zones[1].Phase-(0.713+now*1.75))<1e-10);
    CHECK(zones[0].Speed==0.5&&zones[1].Speed==1.75&&Now==now);
}
int main(int argc,char **argv) {
    CHECK(argc==2);scenario=argv[1];
    Fixture();
    if(!strcmp(scenario,"rates")) {
        double reference[2][4][3];
        const int rates[]={5,30,60,144,240};
        for(unsigned r=0;r<sizeof(rates)/sizeof(rates[0]);r++) {
            Fixture();Fps=rates[r];double last=0;
            for(int i=0;i<=rates[r]*4;i++) {
                double now=i/(double)rates[r];At(now,now-last);last=now;
            }
            for(int z=0;z<2;z++) for(int i=0;i<4;i++) for(int c=0;c<3;c++) {
                if(r==0) reference[z][i][c]=zones[z].rgb[i][c];
                else CHECK(fabs(reference[z][i][c]-zones[z].rgb[i][c])<1e-7);
            }
        }
    } else if(!strcmp(scenario,"live-missed")) {
        double last=0;
        for(int i=0;i<400;i++) {
            Fps=i<100?60:i<200?144:i<300?5:240;
            double dt=i%43==0?0.45:1.0/Fps;double now=last+dt;At(now,dt);last=now;
        }
    } else if(!strcmp(scenario,"xfade")) {
        for(int rate=5;rate<=240;rate+=235) {
            Fixture();Fps=rate;zones[0].XfadeLeft=zones[0].XfadeTotal=0.3;
            double old[1]={1};zones[0].oldR=zones[0].oldG=zones[0].oldB=zones[0].oldGain=zones[0].oldW=old;
            zones[0].oldCount=1;
            At(0.1,0.1);CHECK(fabs(zones[0].XfadeLeft-0.2)<1e-10);
            At(0.45,0.35);
            CHECK(zones[0].XfadeLeft==0&&zones[0].oldR==NULL&&zones[0].oldCount==0);
        }
    } else if(!strcmp(scenario,"legacy")) {
        FixedStep=true;Fps=144;Frame(0.45,0.45);
        CHECK(fabs(zones[0].Phase-(0.137+0.5/144))<1e-10);
    } else CHECK(false);
    printf("Lighting motion %s passed\n",scenario);return 0;
}
