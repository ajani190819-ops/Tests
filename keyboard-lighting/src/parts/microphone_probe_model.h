/* Read-only microphone metadata. Geometry is NOT a direction measurement. */
#ifndef LIGHTING_MICROPHONE_PROBE_MODEL_H
#define LIGHTING_MICROPHONE_PROBE_MODEL_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <wchar.h>
#include <stdarg.h>
#include <stdio.h>

#define MIC_GEOMETRY_LIMIT 64
#define MIC_GEOMETRY_HEADER 18u
#define MIC_GEOMETRY_STRIDE 12u
#define MIC_GEOMETRY_BYTES (MIC_GEOMETRY_HEADER + MIC_GEOMETRY_LIMIT * MIC_GEOMETRY_STRIDE)
#define MIC_REPORT_CAP 32768u
#define MIC_ENDPOINT_LIMIT 32u

typedef struct {
    unsigned count, type;
    int xyz[MIC_GEOMETRY_LIMIT][3]; /* driver coordinates, millimetres; NOT channel mapping */
    int distinct;
} MicGeometry;

typedef struct { wchar_t text[MIC_REPORT_CAP]; size_t used; int full; } MicReport;
typedef int (*MicGeometryQuery)(void *, unsigned char *, unsigned long, unsigned long *);

static unsigned MicU16(const unsigned char *p) { return (unsigned)p[0] | ((unsigned)p[1] << 8); }
static int MicI16(const unsigned char *p) { unsigned v=MicU16(p); return v<32768u?(int)v:(int)v-65536; }

/* Decode the documented little-endian wire layout, never cast untrusted bytes
   to an aligned SDK struct. Unsupported/malformed data leaves the caller intact. */
static int MicGeometryParse(const unsigned char *p,size_t n,MicGeometry *out) {
    if(!p || !out || n<MIC_GEOMETRY_HEADER || n>MIC_GEOMETRY_BYTES) return 0;
    unsigned count=MicU16(p+16),type=MicU16(p+2);
    if(MicU16(p)!=0x0100 || type>2 || count<1 || count>MIC_GEOMETRY_LIMIT) return 0;
    if(n<MIC_GEOMETRY_HEADER+count*MIC_GEOMETRY_STRIDE) return 0;
    for(unsigned i=4;i<12;i+=2) if(MicI16(p+i)<-31416 || MicI16(p+i)>31416) return 0;
    if(MicU16(p+12)>MicU16(p+14)) return 0;
    MicGeometry value;memset(&value,0,sizeof(value));value.count=count;value.type=type;
    for(unsigned i=0;i<count;i++) {
        const unsigned char *c=p+MIC_GEOMETRY_HEADER+i*MIC_GEOMETRY_STRIDE;
        unsigned kind=MicU16(c);
        if(kind>5 && (kind & 15u)!=15u) return 0;
        if(MicI16(c+8)<-15708 || MicI16(c+8)>15708 || MicI16(c+10)<-31416 || MicI16(c+10)>31416) return 0;
        for(unsigned axis=0;axis<3;axis++) {
            value.xyz[i][axis]=MicI16(c+2+axis*2);
            if(i && value.xyz[i][axis]!=value.xyz[0][axis]) value.distinct=1;
        }
    }
    *out=value;return 1;
}

/* Size and payload calls are independently checked. A successful size query
   does not make a failed/short/oversized second response usable. */
static int MicGeometryFetch(MicGeometryQuery query,void *context,MicGeometry *out) {
    unsigned long need=0,got=0;
    if(!query || !out || !query(context,NULL,0,&need)) return 0;
    if(need<MIC_GEOMETRY_HEADER || need>MIC_GEOMETRY_BYTES) return 0;
    unsigned char bytes[MIC_GEOMETRY_BYTES];memset(bytes,0,sizeof(bytes));
    if(!query(context,bytes,need,&got) || got>need) return 0;
    return MicGeometryParse(bytes,(size_t)got,out);
}

static void MicReportAdd(MicReport *r,const wchar_t *format,...) {
    if(r->full) return;
    size_t room=MIC_REPORT_CAP-r->used;
    va_list args;va_start(args,format);
    int n=vswprintf(r->text+r->used,room,format,args);va_end(args);
    if(n<0 || (size_t)n>=room) {r->text[r->used]=0;r->full=1;return;}
    r->used+=(size_t)n;
}

static void MicReportBegin(MicReport *r) {
    memset(r,0,sizeof(*r));
    MicReportAdd(r,L"MICROPHONE CAPABILITY - metadata only\r\n\r\n"
        L"No audio stream is initialized or started by this check. No recording, upload, device/default change or input consent change. "
        L"Any existing opted-in Alive capture continues separately.\r\n"
        L"One-off snapshot; use Check again after device changes. Active Windows capture endpoints are listed separately, not combined into an array. "
        L"Default means eConsole (the input Alive uses); it need not be the built-in array.\r\n"
        L"Geometry is driver-reported physical layout, NOT raw-channel identity, synchronization or a live bearing. "
        L"A name or shared-format channel count cannot prove direction. No Sound Tracking is enabled.\r\n\r\n");
}

static void MicCleanName(wchar_t out[128],const wchar_t *name) {
    size_t i=0;
    if(name) for(;i<127 && name[i];i++) {
        unsigned c=(unsigned)name[i];
        out[i]=(c<32 || c==127 || (c>=0x202a && c<=0x202e) || (c>=0x2066 && c<=0x2069))?L'?':name[i];
    }
    out[i]=0;
    if(!i) wcscpy(out,L"Unnamed capture endpoint");
}

static void MicReportEndpoint(MicReport *r,unsigned index,const wchar_t *name,int isDefault,
                              unsigned channels,unsigned rate,const MicGeometry *geometry) {
    wchar_t label[128];MicCleanName(label,name);
    MicReportAdd(r,L"%u. %ls%ls\r\n",index+1,label,isDefault?L" [default input]":L"");
    if(channels>=1 && channels<=64 && rate>=8000 && rate<=768000)
        MicReportAdd(r,L"  Shared-engine format: %u channel(s), %u Hz. Not a raw-element count.\r\n",channels,rate);
    else MicReportAdd(r,L"  Shared-engine format: unknown / unavailable.\r\n");
    if(geometry && geometry->count>=1 && geometry->count<=MIC_GEOMETRY_LIMIT && geometry->type<=2) {
        const wchar_t *kind[]={L"linear",L"planar",L"3D"};
        MicReportAdd(r,L"  Physical elements: %u (driver-reported geometry, %ls).\r\n",geometry->count,kind[geometry->type]);
        unsigned shown=geometry->count<8?geometry->count:8;
        for(unsigned i=0;i<shown;i++) MicReportAdd(r,L"    Element %u: X=%d, Y=%d, Z=%d mm\r\n",i+1,
                                                    geometry->xyz[i][0],geometry->xyz[i][1],geometry->xyz[i][2]);
        if(shown<geometry->count) MicReportAdd(r,L"    Further element coordinates omitted from this view.\r\n");
        if(!geometry->distinct) MicReportAdd(r,L"  No distinct spatial baseline in the reported coordinates.\r\n");
    } else MicReportAdd(r,L"  Physical elements: unknown. No validated geometry exposed on this endpoint. This does not prove a single microphone.\r\n");
    MicReportAdd(r,L"  Independent synchronized raw channels: NOT VERIFIED (no capture).\r\n"
                   L"  Live source direction / driver bearing: NOT VERIFIED.\r\n\r\n");
}
#endif
