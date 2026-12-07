// Production pixel conversion, rectangle selection and frame freshness gates.
// C# syntax adapted mechanically; synthetic byte buffers and numeric inputs.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <vector>
static const char *scenario;
#define CHECK(c) do {if(!(c)){std::fprintf(stderr,"Head %s line %d: %s\n",scenario,__LINE__,#c);std::exit(1);}}while(0)
struct HeadRect {uint32_t X,Y,Width,Height;};
struct HeadSample {
    double X,Y,Width,Height,Stamp;int Count;bool Found;
    HeadSample(double x,double y,double w,double h,double t,int n,bool found):X(x),Y(y),Width(w),Height(h),Stamp(t),Count(n),Found(found){}
};
struct HeadFrame {
    std::vector<uint8_t> Gray;int Width,Height;double Stamp;
    HeadFrame(std::vector<uint8_t> data,int w,int h,double stamp):Gray(data),Width(w),Height(h),Stamp(stamp){}
};
static const uint8_t *Storage;
static size_t StorageLength;
static int Copies,Wipes;
static void MarshalCopy(const uint8_t *from,std::vector<uint8_t> &to,int start,int length) {
    CHECK(from>=Storage&&from+length<=Storage+StorageLength&&start==0&&(size_t)length==to.size());
    Copies++;std::memcpy(to.data(),from,length);
}
struct WipeRow {
    std::vector<uint8_t> &row;
    ~WipeRow(){std::fill(row.begin(),row.end(),0);Wipes++;}
};
#include "lighting_head_pixels_subject.h"
#include "lighting_head_selection_subject.h"
struct HeadWorker {bool Closing=false,Stopped=false;int State=3;HeadSample *Latest=nullptr;};
struct AliveOptions {bool Camera=false,HeadTracking=false;};
struct Zone {bool Enabled=true;double Master=0.565,Brightness=0.77;const char *Effect="alive";};
static AliveOptions Inputs;
static HeadWorker *Head;
static bool HeadPaused=false;
static Zone zones[2],*Groups[2]={&zones[0],&zones[1]};
static int AliveHeadState,AliveHeadCount,AliveHeadAge;
static double AliveHeadX=-1,AliveHeadY,AliveHeadW,AliveHeadH,TestClock=100;
struct AliveMath {static bool HeadFresh(double age){return age>=0&&age<=0.75;}};
#include "lighting_head_inputs_subject.h"
static void Pixels(int w,int h,int padding=0) {
    int pitch=w*4+padding;std::vector<uint8_t> source(pitch*h,0xcc);
    for(int y=0;y<h;y++) for(int x=0;x<w;x++) {
        int at=y*pitch+x*4;source[at]=(x+y)%256;source[at+1]=(40+x)%256;source[at+2]=(80+5*y)%256;source[at+3]=255;
    }
    Storage=source.data();StorageLength=source.size();
    for(int sign:{-1,1}) {
        Copies=Wipes=0;HeadFrame *f=Copy(Storage,StorageLength,w,h,sign*pitch,42);
        CHECK(f&&f->Width<=320&&f->Height<=240&&f->Stamp==42);
        double scale=std::min(1.0,std::min(320.0/w,240.0/h));
        CHECK(f->Width==std::max(1,(int)(w*scale))&&f->Height==std::max(1,(int)(h*scale)));
        CHECK(Copies==f->Height&&Wipes==1);
        for(int y=0;y<f->Height;y++) for(int x=0;x<f->Width;x++) {
            int sy=std::min(h-1,(int)((y+0.5)*h/f->Height)),sx=std::min(w-1,(int)((x+0.5)*w/f->Width));
            if(sign<0) sy=h-1-sy;
            int at=sy*pitch+sx*4;
            int expected=(54*source[at+2]+183*source[at+1]+19*source[at]+128)>>8;
            CHECK(f->Gray[y*f->Width+x]==expected);
        }
        delete f;
    }
    CHECK(!Copy(Storage,StorageLength-1,w,h,pitch,42));
    CHECK(!Copy(Storage,StorageLength,w,h,w*4-1,42));
    CHECK(!Copy(nullptr,StorageLength,w,h,pitch,42));
    CHECK(!Copy(Storage,StorageLength,4097,h,pitch,42));
    CHECK(!Copy(Storage,StorageLength,w,4097,pitch,42));
    CHECK(!Copy(Storage,StorageLength,0,h,pitch,42));
    CHECK(!Copy(Storage,StorageLength,w,0,pitch,42));
    CHECK(!Copy(Storage,StorageLength,w,h,pitch,NAN));
    CHECK(!Copy(Storage,StorageLength,w,h,pitch,INFINITY));
}
int main(int argc,char **argv) {
    CHECK(argc==2);scenario=argv[1];
    if(!std::strcmp(scenario,"pixels")) {
        Pixels(8,4,8);Pixels(641,361,12);Pixels(180,641,4);Pixels(1,1);
        CHECK(!Copy(Storage,StorageLength,1,1,67108865,42));
    } else if(!std::strcmp(scenario,"selection")) {
        HeadSelection select;std::vector<HeadRect> faces={{10,8,20,24},{60,15,30,30}};
        CHECK(!select.Update(&faces,100,80,1).Found);
        HeadSample h=select.Update(&faces,100,80,1.25);CHECK(h.Found&&h.X==0.75&&h.Y==0.375&&h.Width==0.3&&h.Height==0.375&&h.Count==2);
        faces[0]={0,0,50,60};h=select.Update(&faces,100,80,1.5);CHECK(h.Found&&h.X==0.75);
        std::vector<HeadRect> none;h=select.Update(&none,100,80,1.75);CHECK(!h.Found&&h.X==0&&h.Y==0&&h.Count==0);
        faces={{10,8,20,24}};CHECK(!select.Update(&faces,100,80,2.2).Found);
        CHECK(select.Update(&faces,100,80,2.45).Found);
        CHECK(!select.Update(&faces,100,80,3.21).Found);
        CHECK(select.Update(&faces,100,80,3.46).Found);
        CHECK(!select.Update(&faces,100,80,1).Found);
        select.Reset();CHECK(!select.Update(&faces,100,80,1.25).Found);
        for(HeadRect bad:std::vector<HeadRect>{{99,0,20,20},{0,79,20,20},{0,0,0,20},{0,0,20,0},{0xffffffff,0,20,20}}) {
            bool threw=false;faces={bad};try {select.Update(&faces,100,80,2);}catch(const std::runtime_error&){threw=true;}CHECK(threw);
        }
        for(double stamp:{(double)NAN,(double)INFINITY}) {bool threw=false;try {select.Update(&none,100,80,stamp);}catch(const std::runtime_error&){threw=true;}CHECK(threw);}
        faces=std::vector<HeadRect>(17,{0,0,10,10});bool threw=false;try{select.Update(&faces,100,80,4);}catch(const std::runtime_error&){threw=true;}CHECK(threw);
        threw=false;try{select.Update(nullptr,100,80,4);}catch(const std::runtime_error&){threw=true;}CHECK(threw);
    } else if(!std::strcmp(scenario,"inputs")) {
        HeadSample sample(0.2,0.4,0.2,0.3,100,1,true);HeadWorker worker;worker.Latest=&sample;Head=&worker;
        for(bool camera:{false,true}) for(bool permit:{false,true}) {
            Inputs.Camera=camera;Inputs.HeadTracking=permit;TickHeadInputs();
            CHECK((AliveHeadX>=0)==(camera&&permit));
        }
        CHECK(AliveHeadX==0.2&&AliveHeadY==0.4&&AliveHeadW==0.2&&AliveHeadH==0.3&&AliveHeadCount==1&&AliveHeadAge==0&&AliveHeadState==3);
        for(double age:{-0.0001,0.7501,(double)NAN,(double)INFINITY}) {sample.Stamp=TestClock-age;TickHeadInputs();CHECK(AliveHeadX<0&&AliveHeadState==8&&AliveHeadCount==0);}
        sample.Stamp=TestClock-0.75;TickHeadInputs();CHECK(AliveHeadX==0.2&&AliveHeadAge==750);
        sample.Found=false;worker.State=2;TickHeadInputs();CHECK(AliveHeadX<0&&AliveHeadState==2&&AliveHeadCount==1);
        sample.Found=true;worker.Latest=nullptr;worker.State=4;TickHeadInputs();CHECK(AliveHeadState==4&&AliveHeadX<0);
        Head=nullptr;TickHeadInputs();CHECK(AliveHeadState==4&&AliveHeadX<0);Head=&worker;worker.Latest=&sample;
        worker.Closing=true;TickHeadInputs();CHECK(AliveHeadState==6&&AliveHeadX<0);worker.Stopped=true;TickHeadInputs();CHECK(AliveHeadState==4&&AliveHeadX<0);worker.Closing=false;
        HeadPaused=true;TickHeadInputs();CHECK(AliveHeadState==5&&AliveHeadX<0);HeadPaused=false;
        for(int cause=0;cause<4;cause++) {
            for(Zone &z:zones) {z.Enabled=cause!=0;z.Master=cause==1?0:0.565;z.Brightness=cause==2?0:0.77;z.Effect=cause==3?"static":"alive";}
            TickHeadInputs();CHECK(AliveHeadState==5&&AliveHeadX<0);
        }
        zones[0].Effect="facetrack";zones[0].Enabled=true;zones[0].Master=0.565;zones[0].Brightness=0.77;
        zones[1].Effect="static";sample.Stamp=TestClock;worker.State=3;worker.Latest=&sample;TickHeadInputs();
        CHECK(AliveHeadX==0.2&&AliveHeadState==3); // independent face effect, no Alive
        zones[0].Master=0;TickHeadInputs();CHECK(AliveHeadState==5&&AliveHeadX<0);
        zones[0].Master=0.565;Inputs.HeadTracking=false;TickHeadInputs();CHECK(AliveHeadState==0&&AliveHeadX<0);
    } else CHECK(false);
    std::printf("Lighting Head %s passed\n",scenario);return 0;
}
