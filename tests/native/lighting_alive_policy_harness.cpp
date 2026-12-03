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
// Actual production per-group control block and Alive shader with recording
// palette/Fade/output; only the adjacent full-frame UI/fade work is excluded.
struct Zone {
    bool Enabled=true,Loop=false,Mirror=false,Reverse=false;
    double Master=0.565,Brightness=0.77,Speed=1,Phase=0;
    const char *Effect="alive",*Name="kbd";int N=4;double Pos[12]={};
    AliveAgent Creature;
    double Direction() const {return Reverse?-1.0:1.0;}
};
static struct {bool CameraMirror=false,Computer=true,Playback=true,Microphone=false,Camera=true,Clock=true,HeadTracking=false;int NightStart=23,NightEnd=7,BarFront=500;} Inputs;
static struct {double LocalHour=-1;} TestSys;
static auto Sys=&TestSys;
static Zone *Groups[2]={};
static int OverlayMode=0;
static double AliveActivity=0,AliveSound=0,AliveMovement=0,brainLoad=0,brainBattery=0,brainA=0,brainB=0,brainC=0,brainD=0;
static double AliveHeadX=-1,AliveHeadY=0,AliveHeadW=0,AliveHeadH=0;
static int AliveHeadState=0,AliveHeadCount=0,AliveHeadAge=1000;
static double aliveEnergy=0.15,roomLight=0,motionA=0,motionB=0,motionC=0,motionD=0;
static int AliveKeysMode=-1,AliveBarMode=-1,AliveMood=0;
static bool FixedStep=false;
static double NominalDt=1.0/60;
static double TestGlow[12],TestPalette[12],LastPalette;
static void GroupPal(const Zone &gr,double f,double *r,double *g,double *b) {(void)gr;LastPalette=f;*r=*g=*b=1;}
static void Fade(double r,double g,double b,double w,double *rr,double *gg,double *bb) {(void)r;(void)g;(void)b;*rr=*gg=*bb=w;}
static void SetZoneG(const Zone &gr,int slot,double r,double g,double b) {(void)gr;CHECK(r==g&&g==b);TestGlow[slot]=r;TestPalette[slot]=LastPalette;}
static void BlankGroup(const Zone &gr) {for(int i=0;i<gr.N;i++) TestGlow[i]=0;}
#include "lighting_alive_policy_render_subject.h"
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
        CHECK(left.Mode==2&&right.Mode==2&&sound.Mode==3&&cpu.Mode==2);
        CHECK(left.Goal<0.3&&left.Position<0.35&&right.Goal>0.7&&right.Position>0.65);
        CHECK(right.Position-left.Position>0.35&&std::abs(quiet.Position-right.Position)>0.1);
        CHECK(std::abs(quiet.Goal-left.Goal)>0.05); // a roam can pass near an attended location
        CHECK(sound.Split>quiet.Split&&sound.Pace>0.3);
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
        CHECK(reverse.Creature.Position>0.65);
        RenderGroup(reverse,10,0);CHECK(TestGlow[0]>TestGlow[3]*1.15);
        Zone mirrored=ShapeZone();mirrored.Mirror=true;GroupSeconds(mirrored,10);
        RenderGroup(mirrored,10,0);CHECK(std::abs(TestGlow[0]-TestGlow[3])<1e-12&&std::abs(TestGlow[1]-TestGlow[2])<1e-12);
        Inputs.CameraMirror=true;Zone selfie=ShapeZone();GroupSeconds(selfie,10);CHECK(selfie.Creature.Position>0.65);
        Inputs.CameraMirror=false;brainA=0;
        for(int reason=0;reason<4;reason++) {
            Zone off=left;
            if(reason==0) off.Enabled=false;else if(reason==1) off.Master=0;else if(reason==2) off.Brightness=0;else off.Effect="static";
            AliveKeysMode=AliveBarMode=-1;StepGroup(off,0,0.2);
            CHECK(!off.Creature.Ready&&off.Creature.Position==0.5&&off.Creature.Mode==0&&off.Creature.Blend==0);
            CHECK(AliveKeysMode==-1&&AliveBarMode==-1);
        }
        AliveSound=0.65;Zone sound=ShapeZone();GroupSeconds(sound,4);
        CHECK(sound.Creature.Mode==3&&AliveKeysMode==3&&sound.Creature.Pace>0.3);AliveSound=0;
        Zone key=ShapeZone(),bar=ShapeZone(12);bar.Speed=2;bar.Loop=true;
        for(int i=0;i<600;i++) {StepGroup(key,0,1.0/60);StepGroup(bar,1,1.0/60);}
        CHECK(std::abs(key.Phase-10)<1e-11&&std::abs(bar.Phase-20)<1e-11);
        CHECK(key.Creature.Position!=bar.Creature.Position&&AliveKeysMode==key.Creature.Mode&&AliveBarMode==bar.Creature.Mode);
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
        Advance(keys.Creature,60,2,0.6,0.1,0,0.8);Advance(bar.Creature,60,2,0,0,0.6);
        AliveActivity=0.625;AliveSound=0.875;AliveMovement=0.425;
        unsigned char bytes[ALIVE_TRACE_LENGTH+2];std::memset(bytes,0xcd,sizeof(bytes));int length=0;
        WriteAliveTrace(bytes+1,length);CHECK(length==ALIVE_TRACE_LENGTH&&bytes[0]==0xcd&&bytes[sizeof(bytes)-1]==0xcd);
        AliveTrace parsed;CHECK(ParseAliveTrace((const char*)bytes+1,length,&parsed));
        CHECK(parsed.mask==15&&parsed.live[0]==625&&parsed.live[1]==875&&parsed.live[2]==425);
        CHECK(parsed.clock==1&&parsed.nightStart==23&&parsed.nightEnd==7&&parsed.barFront==500);
        for(int z=0;z<2;z++) {
            AliveAgent &a=Groups[z]->Creature;AliveGroupTrace &g=parsed.group[z];
            CHECK(g.flags==(z==0?1:15)&&g.mode==a.Mode+1&&g.candidate==a.Candidate+1);
            CHECK(g.position==TraceUnit(z==0?a.Position:1-a.Position)&&g.goal==TraceUnit(z==0?a.Goal:1-a.Goal));
            CHECK(g.velocity==TraceUnit(0.5+(z==0?a.Velocity:-a.Velocity)*0.5)*2-1000);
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
        keys.Creature.awakeAge=200;keys.Creature.Energy=0.3;
        Advance(keys.Creature,60,65,0,0,0,0,0,0,0,0,1,false,1);
        CHECK(keys.Creature.SleepStage==3);Groups[0]=&keys;length=0;WriteAliveTrace(bytes+1,length);
        CHECK(ParseAliveTrace((const char*)bytes+1,length,&parsed));
        CHECK(parsed.group[0].stage==keys.Creature.SleepStage&&parsed.group[0].depth==TraceUnit(keys.Creature.SleepDepth));
        CHECK(parsed.group[0].sleepLeft==TraceSeconds(keys.Creature.SleepLeft)&&parsed.group[0].night==1000&&parsed.group[0].event==7);
        Zone held=ShapeZone();held.Creature.Advance(0.01,0.1,false,0,0,0,0.8,0,0,0,0);
        Groups[0]=&held;length=0;WriteAliveTrace(bytes+1,length);
        CHECK(ParseAliveTrace((const char*)bytes+1,length,&parsed)&&parsed.group[0].mode==1&&parsed.group[0].candidate==3);
        Groups[0]=&keys;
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
        CHECK(held.Goal==goal&&held.Reason==2); // weaker competing sound does not steal focus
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
            Advance(agent,60,3,0,load,sound,move);CHECK(agent.Target!=0&&agent.Interest>0.9);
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
        Advance(light,60,5);CHECK(light.SleepStage==0&&light.Energy>0.449);
        AliveAgent deep;deep.awakeAge=200;deep.Energy=0.3;
        Advance(deep,60,65,0,0,0,0,0,0,0,0,1,false,1);
        CHECK(deep.SleepStage==3&&deep.SleepDepth>0.85&&deep.CommitLeft==0);
        double left=deep.SleepLeft;Advance(deep,60,0.2,0,0,1,0,0,0,0,0,1,false,0);
        CHECK(deep.SleepStage==3&&deep.SleepLeft<left&&deep.SleepLeft>left-0.21); // clock change cannot skip sleep
        Advance(deep,60,1);CHECK(deep.SleepStage==3);
        Advance(deep,60,3,0,0,0.7);CHECK(deep.SleepStage==3); // enough to wake light sleep, not deep
        Advance(deep,60,1,0,0,0.95);CHECK(deep.SleepStage==3);
        Advance(deep,60,0.6,0,0,0.95);CHECK(deep.SleepStage==4&&deep.LastEvent==9);
        AliveAgent background;background.awakeAge=200;background.Energy=0.3;
        Advance(background,60,90,0,0,0.95,0,0,0,0,0,1,false,1);
        CHECK(background.SleepStage==3&&background.LastEvent==7); // unchanged strong background is not a wake event
        AliveAgent active;Advance(active,5,300,0.6,0,0,0,0,0,0,0,1,false,1);
        CHECK(active.SleepStage==0&&active.Night==1); // clock preference is not scheduled sleep
    } else if(!std::strcmp(scenario,"supervisor-time")) {
        double reference[4]={};
        int rateIndex=0;
        for(int rate:{5,60,144,240}) {
            AliveAgent agent;Advance(agent,rate,300,0,0,0,0,0,0,0,0,1,false,1);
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
            CHECK(a.Target!=0&&a.CommitLeft>0);
            double p=a.Position;
            int mask=source==0?14:source==1?9:7;
            a.Advance(0,1,false,1,1,1,1,1,1,1,1,1,mask);
            CHECK(a.Target==0&&a.Interest==0&&a.Goal==p&&a.Position==p&&a.LastEvent==11&&a.SampleMask==-1);
            for(int i=0;i<8;i++) {bool masked=i<2||i==7?!(mask&1):i==2?!(mask&6):!(mask&8);if(masked) CHECK(a.Feature(i)==0);}
            Advance(a,60,1,0,0,0,0,0,0,0,0,1,false,0,mask);
            CHECK(a.SampleMask==mask&&a.LastEvent==11);
            a.SleepStage=3;a.SleepDepth=0.92;a.SleepLeft=400;a.Reset();
            CHECK(!a.Ready&&a.SleepStage==0&&a.Target==0&&a.LastEvent==0&&a.SleepLeft==0&&a.SleepDepth==0&&a.Energy==0.78&&a.Interest==0);
            for(int i=0;i<7;i++) CHECK(a.baseline[i]==0&&a.habit[i]==0&&a.eventLevel[i]==0&&a.sleepBackground[i]==0);
        }
        AliveAgent adapted;Advance(adapted,60,45,0,0,0.7);CHECK(adapted.habit[2]>0.8);
        adapted.Reset();for(int i=0;i<7;i++) CHECK(adapted.habit[i]==0&&adapted.baseline[i]==0&&adapted.sleepBackground[i]==0);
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
            bool swap=mirror!=reverse;
            CHECK(swap?gr.Creature.Goal>0.8:gr.Creature.Goal<0.2);
            AliveHeadX=0.9;GroupSeconds(gr,2,rate);
            CHECK(swap?gr.Creature.Goal<0.4:gr.Creature.Goal>0.6);
            CHECK(gr.Master==0.565&&gr.Brightness==0.77&&gr.Speed==1&&gr.Phase>3.99);
        }
        Inputs.CameraMirror=false;AliveHeadX=0.1;
        Zone bar=ShapeZone(12);bar.Name="bar";bar.Loop=true;GroupSeconds(bar,3);
        CHECK(bar.Creature.Target==7&&bar.Creature.Goal>0.25&&bar.Creature.Goal<0.4);
        AliveHeadX=0.9;GroupSeconds(bar,3);CHECK(bar.Creature.Goal>0.6&&bar.Creature.Goal<0.75);
        AliveHeadX=-1;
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
