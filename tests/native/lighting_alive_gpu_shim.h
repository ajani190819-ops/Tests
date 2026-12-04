/* Native/string/map primitives for the mechanically adapted production PDH
   decoder. Synthetic bounded buffers only; no PDH, GPU, drivers or I/O. */
#include <map>
#include <string>
#include <cctype>
static std::string GpuLower(const char *s) {
    std::string out=s?s:"";
    for(char &c:out) c=(char)std::tolower((unsigned char)c);
    return out;
}
static bool GpuStarts(const std::string &s,const char *prefix) {return s.rfind(prefix,0)==0;}
static int GpuFind(const std::string &s,const char *text,int from=0) {
    auto n=s.find(text,(size_t)from);return n==std::string::npos?-1:(int)n;
}
struct GpuValue {uint32_t Status;double Number;};
struct GpuItem {const char16_t *Name;GpuValue Data;};
static_assert(sizeof(GpuItem)==24,"PDH item ABI");
static int16_t GpuRead(const char16_t *at,int i) {int16_t v;std::memcpy(&v,at+i,sizeof(v));return v;}
static std::string GpuName(const char16_t *at,int length) {
    std::string out;
    for(int i=0;i<length;i++) {auto v=(uint16_t)GpuRead(at,i);out+=(char)(v<128?v:'?');}
    return out;
}
#include "lighting_alive_gpu_subject.h"
static std::string GpuEngine(int pid,int engine,int physical) {
    return "pid_"+std::to_string(pid)+"_luid_0x00000000_0x00001234_phys_"+std::to_string(physical)+"_eng_"+std::to_string(engine)+"_engtype_3D";
}
static void GpuCases() {
    GpuEngineLevels levels;
    levels.Add(GpuEngine(1,0,0).c_str(),25,0);levels.Add(GpuEngine(2,0,0).c_str(),35,1);
    levels.Add(GpuEngine(3,1,0).c_str(),50,0);levels.Add(GpuEngine(4,0,1).c_str(),45,0);
    CHECK(levels.Count()==3&&std::abs(levels.Peak-0.6)<1e-12);
    levels.Add(GpuEngine(4,0,1).c_str(),80,0);CHECK(levels.Peak==1);
    for(const char *name:{(const char *)nullptr,"_Total","pid_12","pid_12_luid_x_eng_0_engtype_3D","pid_12_luid_x_phys_0_engtype_3D"}) levels.Add(name,99,0);
    levels.Add(GpuEngine(9,9,0).c_str(),99,2);levels.Add(GpuEngine(9,9,0).c_str(),NAN,0);
    levels.Add(GpuEngine(9,9,0).c_str(),INFINITY,0);levels.Add(GpuEngine(9,9,0).c_str(),-1,0);levels.Add((GpuEngine(9,9,0)+std::string(241,'x')).c_str(),99,0);
    CHECK(levels.Count()==3);
    levels.Add("PID_10_LUID_0X00000000_0X00001234_PHYS_0_ENG_1_ENGTYPE_3D",10,0);
    CHECK(levels.Count()==3);
    alignas(8) unsigned char data[1024]={};
    for(int i=0;i<2;i++) {
        std::u16string text;for(char c:GpuEngine(i+1,0,0))text+=(char16_t)c;
        char16_t *name=(char16_t *)(data+48+i*400);
        std::memcpy(name,text.c_str(),(text.size()+1)*2);
        GpuItem item={name,{(uint32_t)i,i==0?25.0:35.0}};std::memcpy(data+i*24,&item,24);
    }
    double v=0;
    CHECK(Decode(data,1024,2,v)&&std::abs(v-0.6)<1e-12);
    CHECK(Decode(data,1024,3,v)&&std::abs(v-0.35)<1e-12); // first name overlaps the third item
    for(int count:{-1,0,4097})CHECK(!Decode(data,1024,count,v));
    CHECK(!Decode(data,47,2,v)&&!Decode(data,1048577,2,v)&&!Decode(nullptr,1024,2,v));
    auto name=(char16_t *)data;std::memcpy(data,&name,sizeof(name)); // string overlaps item array
    CHECK(Decode(data,1024,2,v)&&std::abs(v-0.35)<1e-12);
    name=(char16_t *)(data+1024);std::memcpy(data+24,&name,sizeof(name));CHECK(!Decode(data,1024,2,v));
    // Bounds apply before UTF16 reads, including misaligned and unterminated names.
    name=(char16_t *)(data+49);std::memcpy(data,&name,sizeof(name));CHECK(!Decode(data,1024,2,v));
    name=(char16_t *)(data+1022);std::memcpy(data,&name,sizeof(name));int16_t one=1;std::memcpy(data+1022,&one,2);
    CHECK(!Decode(data,1024,2,v));
    name=(char16_t *)(data+48);std::memcpy(data,&name,sizeof(name));
    for(int i=0;i<241;i++)std::memcpy(data+48+i*2,&one,2);
    CHECK(!Decode(data,1024,2,v));
}
