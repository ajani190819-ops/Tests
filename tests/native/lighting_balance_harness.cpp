/* Real C# immutable RGB calibration + SetZoneG/Solid, syntax-adapted only. No I/O. */
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
static const char *scenario;
#define CHECK(c) do {if(!(c)){std::fprintf(stderr,"Output balance %s line %d: %s\n",scenario,__LINE__,#c);std::exit(1);}} while(0)
#include "lighting_balance_value_subject.h"
struct Zone {int N=2;int Idx[2]={0,1};double Brightness=1,Master=1;OutputBalance *Balance=nullptr;};
static int LampCount=2,seeds;
static double R[4],G[4],B[4],er[4],eg[4],eb[4],*fr=R,*fg=G,*fb=B,RoomFactor=1;
static Zone key,bar,*Groups[2]={&key,&bar};
static double previewR[4],previewG[4],previewB[4];
static int shownR[4],shownG[4],shownB[4];
static const char *hexPairs="0123456789abcdef";
static double Brightness=1,nextFrameAt;
static int pushes,previews;
static void Push(bool force) {CHECK(force);pushes++;}
static void PublishFrame() {previews++;}
static void SeedLamp(int i) {CHECK(i>=0&&i<LampCount);seeds++;}
#include "lighting_balance_output_subject.h"
static void RGB(Zone &z,double r,double g,double b) {SetZoneG(&z,0,r,g,b);}
static void Identity(void) {
    Zone z;OutputBalance point(100,100,100);z.Balance=&point;
    for(double br:{0.0,0.0001,0.001,0.01,0.1,0.5,1.0}) {
        z.Master=br;RGB(z,255,255,255);CHECK(R[0]==G[0]&&G[0]==B[0]);
        double expected=br<=0.0005?0:br>=0.9995?255:255*(0.0022*(br<0.01?br/0.01:1)+0.9978*std::pow(br,1.95));
        CHECK(std::abs(R[0]-expected)<1e-12&&z.Master==br&&z.Brightness==1);
        double before=R[0];z.Balance=nullptr;RGB(z,255,255,255);CHECK(R[0]==before);z.Balance=&point;
    }
    z.Master=1;RGB(z,500,-4,128);CHECK(R[0]==255&&G[0]==0&&B[0]==128);
    CHECK(seeds>0);
}
static void Gains(void) {
    Zone z;OutputBalance point(100,84,57);z.Balance=&point;
    for(double master:{0.0,0.001,0.1,0.5,1.0}) for(double brightness:{0.0,0.1,0.77,1.0}) for(double room:{0.0,0.2,1.0}) {
        z.Master=master;z.Brightness=brightness;RoomFactor=room;
        z.Balance=nullptr;RGB(z,255,200,127);double base[]={R[0],G[0],B[0]};z.Balance=&point;
        RGB(z,255,200,127);
        CHECK(R[0]==base[0]&&std::abs(G[0]-base[1]*0.84)<1e-12&&std::abs(B[0]-base[2]*0.57)<1e-12);
        CHECK(R[0]<=base[0]&&G[0]<=base[1]&&B[0]<=base[2]&&R[0]>=0&&G[0]>=0&&B[0]>=0);
        CHECK(z.Master==master&&z.Brightness==brightness&&RoomFactor==room);
    }
    z.Master=z.Brightness=RoomFactor=1;RGB(z,255,255,255);
    CHECK(R[0]==255&&G[0]==255*0.84&&B[0]==255*0.57); // strongest available red is retained
    RGB(z,0,0,0);CHECK(R[0]==0&&G[0]==0&&B[0]==0);
}
static void Limits(void) {
    for(int r:{-1,0,1,99,100,101}) for(int g:{-1,0,1,100,101}) for(int b:{-1,0,50,100,101}) {
        OutputBalance point(r,g,b);Zone z;z.Balance=&point;RGB(z,255,255,255);
        CHECK(point.Red==(r>=0&&r<=100?r:100)&&point.Green==(g>=0&&g<=100?g:100)&&point.Blue==(b>=0&&b<=100?b:100));
        CHECK(R[0]>=0&&R[0]<=255&&G[0]>=0&&G[0]<=255&&B[0]>=0&&B[0]<=255);
        CHECK(R[0]==255*(point.Red/100.0)&&G[0]==255*(point.Green/100.0)&&B[0]==255*(point.Blue/100.0));
        z.Master=0;RGB(z,255,255,255);CHECK(R[0]==0&&G[0]==0&&B[0]==0);
    }
    Zone z;R[0]=1;G[0]=2;B[0]=3;int before=seeds;
    SetZoneG(&z,-1,255,255,255);SetZoneG(&z,2,255,255,255);
    z.Idx[0]=-1;RGB(z,255,255,255);z.Idx[0]=LampCount;RGB(z,255,255,255);
    CHECK(R[0]==1&&G[0]==2&&B[0]==3&&seeds==before);
}
static void SolidOutput(void) {
    OutputBalance k(100,84,57),b(93,100,75);key.Balance=&k;bar.Balance=&b;
    key.Idx[0]=-1;key.Idx[1]=0;bar.Idx[0]=1;bar.Idx[1]=3;LampCount=3;
    for(double brightness:{0.0,0.2,1.0}) {
        Brightness=brightness;key.Master=0;bar.Brightness=0; // preserve this method's old contract
        for(int i=0;i<4;i++) er[i]=eg[i]=eb[i]=0.6;
        nextFrameAt=9;Solid(255,200,127);
        CHECK(R[0]==255*brightness&&G[0]==200*brightness*0.84&&B[0]==127*brightness*0.57);
        CHECK(R[1]==255*brightness*0.93&&G[1]==200*brightness&&B[1]==127*brightness*0.75);
        CHECK(R[2]==255*brightness&&G[2]==200*brightness&&B[2]==127*brightness); // ungrouped stays raw
        for(int i=0;i<3;i++) CHECK(er[i]==0&&eg[i]==0&&eb[i]==0);
        CHECK(er[3]==0.6&&eg[3]==0.6&&eb[3]==0.6&&nextFrameAt==-1);
        CHECK(key.Master==0&&bar.Brightness==0&&Brightness==brightness);
    }
    key.Balance=nullptr;Brightness=1;Solid(500,-1,128);
    CHECK(R[0]==255&&G[0]==0&&B[0]==128&&R[1]==255*0.93&&G[1]==0&&B[1]==128*0.75);
    CHECK(pushes==4&&previews==4);
}
static void Preview(void) {
    Zone z;unsigned char bytes[32];
    for(int r:{0,33,100}) for(int g:{0,57,100}) for(int b:{0,84,100}) {
        OutputBalance point(r,g,b);z.Balance=&point;
        for(double br:{0.0,0.1,0.5,1.0}) {
            z.Master=br;RGB(z,255,255,255);CommitPreview();
            CHECK(previewR[0]==previewG[0]&&previewG[0]==previewB[0]);
            CHECK(shownR[0]==shownG[0]&&shownG[0]==shownB[0]);
            CHECK(std::abs(R[0]-previewR[0]*r/100.0)<1e-12&&std::abs(G[0]-previewG[0]*g/100.0)<1e-12&&std::abs(B[0]-previewB[0]*b/100.0)<1e-12);
            int w=0;WritePreviewColours(bytes,w);CHECK(w==12&&!std::memcmp(bytes,bytes+2,2)&&!std::memcmp(bytes,bytes+4,2));
        }
        z.Master=1;RGB(z,31,128,250);CommitPreview();int w=0;WritePreviewColours(bytes,w);CHECK(!std::memcmp(bytes,"1f80fa",6));
    }
    key.Balance=bar.Balance=nullptr;Brightness=1;Solid(255,255,255);CommitPreview();
    CHECK(shownR[0]==255&&shownG[0]==255&&shownB[0]==255);
    SetOne(0,5,99,240);CommitPreview();CHECK(shownR[0]==5&&shownG[0]==99&&shownB[0]==240);
    Blank();CommitPreview();for(int i=0;i<LampCount;i++) CHECK(shownR[i]==0&&shownG[i]==0&&shownB[i]==0);
}
int main(int argc,char **argv) {
    CHECK(argc==2);scenario=argv[1];
    if(!std::strcmp(scenario,"preview")) Preview();else if(!std::strcmp(scenario,"identity")) Identity();else if(!std::strcmp(scenario,"gains")) Gains();
    else if(!std::strcmp(scenario,"limits")) Limits();else if(!std::strcmp(scenario,"solid")) SolidOutput();else CHECK(0);
    std::puts("Lighting output balance passed");return 0;
}
