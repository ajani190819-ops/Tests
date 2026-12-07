/* Execute the canonical C renderer; only Win32 colour/time typedefs are fake.
   The quality oracle integrates a separately rasterized 16x-resolution mark
   over an 8x8 destination-pixel footprint. No GDI, desktop or app launch. */
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <limits.h>
#include <time.h>

typedef uint32_t COLORREF;
typedef uint64_t ULONGLONG;
#define RGB(r,g,b) ((COLORREF)((r) | ((g) << 8) | ((b) << 16)))
#define GetRValue(c) ((int)((c) & 255))
#define GetGValue(c) ((int)(((c) >> 8) & 255))
#define GetBValue(c) ((int)(((c) >> 16) & 255))

static int allocations, releases, live, failAllocation;
static void *EmblemAllocate(size_t bytes) {
    allocations++;
    if (failAllocation) return NULL;
    void *p = malloc(bytes);
    if (p) live++;
    return p;
}
static void EmblemFree(void *p) {
    if (p) { releases++; live--; assert(live >= 0); }
    free(p);
}
#define malloc EmblemAllocate
#define free EmblemFree
#ifndef EMBLEM_ENGINE_FILE
#define EMBLEM_ENGINE_FILE "../../shared/win32/suite_emblem.c"
#endif
#include EMBLEM_ENGINE_FILE
#undef malloc
#undef free

static const double tau = 6.283185307179586;
static const COLORREF pale = RGB(246,249,254), shadow = RGB(196,212,234);
static const uint32_t background = 0x00181b24;
static void Fill(uint32_t *pixels, size_t n, uint32_t value) {
    for (size_t i = 0; i < n; i++) pixels[i] = value;
}
static double InkCenter(const uint32_t *pixels, int n) {
    double weight = 0, xsum = 0, ysum = 0;
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
        double ink = (pixels[y*n+x] >> 16) & 255;
        weight += ink; xsum += x * ink; ysum += y * ink;
    }
    assert(weight > n*n*10.0);
    double mid = (n-1)*0.5;
    return hypot(xsum/weight-mid, ysum/weight-mid);
}
/* Independent normalized-coordinate mapping, dense nearest samples, then
   coverage integration. This is not the production bilinear/4x4 sampler. */
static double ReferenceError(const uint32_t *pixels, const uint32_t *reference,
                             int n, double angle, uint32_t bg) {
    int high = n*16;
    double c = cos(angle), s = sin(angle), error = 0, peak = 0;
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
        double sum[4] = {0,0,0,0};
        for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) {
            double u = 2.0*(x+(i+0.5)/8.0)/n-1.0;
            double v = 2.0*(y+(j+0.5)/8.0)/n-1.0;
            int column = (int)floor((c*u+s*v+1.0)*0.5*high);
            int row = (int)floor((-s*u+c*v+1.0)*0.5*high);
            if (column < 0 || column >= high || row < 0 || row >= high) continue;
            uint32_t pixel = reference[row*high+column];
            double alpha = (pixel >> 24)/255.0;
            sum[3] += alpha;
            for (int k = 0; k < 3; k++) sum[k] += ((pixel >> (8*k)) & 255)*alpha;
        }
        for (int k = 0; k < 3; k++) {
            double expected = sum[k]/64.0 + ((bg >> (8*k)) & 255)*(1.0-sum[3]/64.0);
            double delta = fabs(((pixels[y*n+x] >> (8*k)) & 255)-expected);
            error += delta; if (delta > peak) peak = delta;
        }
    }
    printf("quality n=%d angle=%.4f MAE=%.4f peak=%.2f\n", n, angle, error/(n*n*3.0), peak);
    return error/(n*n*3.0);
}
static void Quality(int enforce) {
    /* Native 36/42/44/52/56-DIP headers at 100/125/150/200%, plus 300/400% Hub. */
    const int sizes[] = {36,42,44,45,52,54,55,56,63,65,66,70,72,78,84,88,104,112,156,208};
    const double angles[] = {0,0.17,0.71,1.11,1.57};
    for (int theme = 0; theme < 2; theme++) for (size_t z = 0; z < sizeof(sizes)/sizeof(sizes[0]); z++) {
        int n = sizes[z], high = n*16;
        COLORREF nearColor = theme ? RGB(30,88,180) : pale;
        COLORREF farColor = theme ? RGB(25,36,52) : shadow;
        uint32_t bg = theme ? 0x00eef1f6 : background;
        uint32_t *reference = malloc((size_t)high*high*sizeof(uint32_t));
        uint32_t *pixels = malloc((size_t)n*n*sizeof(uint32_t));
        assert(reference && pixels);
        SuiteEmblemRasterize(reference, high, nearColor, farColor);
        SuiteEmblemEngine engine = {0};
        for (int a = 0; a < 5; a++) {
            Fill(pixels, (size_t)n*n, bg);
            SuiteEmblemDraw(&engine, pixels, n, n, 0, 0, n, angles[a], nearColor, farColor);
            double error = ReferenceError(pixels, reference, n, angles[a], bg);
            if (enforce) assert(error < 2.0);
        }
        SuiteEmblemRelease(&engine); free(reference); free(pixels);
    }
}
static void Centering(int enforce) {
    uint32_t pixels[65*65]; SuiteEmblemEngine engine = {0};
    for (int z = 0; z < 2; z++) {
        int n = z ? 65 : 52;
        for (int i = 0; i < 24; i++) {
            Fill(pixels, (size_t)n*n, 0);
            SuiteEmblemDraw(&engine, pixels, n, n, 0, 0, n, tau*i/24.0, RGB(255,255,255), RGB(255,255,255));
            double offset = InkCenter(pixels, n);
            printf("center n=%d angle=%d offset=%.4fpx\n",n,i,offset);
            if (enforce) assert(offset < 0.10);
        }
    }
    SuiteEmblemRelease(&engine);
}
static void Stability(void) {
    uint32_t pixels[52*52]; SuiteEmblemEngine engine = {0};
    double lo = 1e20, hi = 0;
    for (int frame = 0; frame < 120; frame++) {
        Fill(pixels,52*52,0);
        SuiteEmblemDraw(&engine,pixels,52,52,0,0,52,tau*frame/600.0,RGB(255,255,255),RGB(255,255,255));
        double ink = 0;
        for (int i = 0; i < 52*52; i++) ink += pixels[i] & 255;
        if (ink < lo) lo = ink;
        if (ink > hi) hi = ink;
    }
    printf("120-frame coverage range %.4f%%\n",100*(hi-lo)/lo);
    assert((hi-lo)/lo < 0.01);
    SuiteEmblemRelease(&engine);
}
static void Premultiplied(void) {
    SuiteEmblemEngine engine = {0};
    SuiteEmblemEnsure(&engine,32,pale,shadow);
    int n = engine.sourceSize;
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++)
        engine.source[y*n+x] = x < n/2 ? 0xff0070ff : 0x00ff00ff;
    uint32_t pixels[32*32]; Fill(pixels,32*32,0x00141e28);
    SuiteEmblemDraw(&engine,pixels,32,32,0,0,32,0.13,pale,shadow);
    for (int i = 0; i < 32*32; i++) {
        /* Transparent magenta must not bleed into an opaque blue edge. */
        assert(((pixels[i] >> 16) & 255) <= 20);
    }
    /* An exactly uniform half-alpha source has an exact background composite;
       no repeated alpha multiplication or intermediate rounding is allowed. */
    Fill(engine.source,(size_t)n*n,0x800040c0);
    Fill(pixels,32*32,0x00141e28);
    SuiteEmblemDraw(&engine,pixels,32,32,0,0,32,0.13,pale,shadow);
    assert(pixels[16*32+16] == 0x000a2f74);
    Fill(engine.source,(size_t)n*n,0x00ff00ff);
    Fill(pixels,32*32,0x00141e28);
    SuiteEmblemDraw(&engine,pixels,32,32,0,0,32,0.13,pale,shadow);
    for (int i = 0; i < 32*32; i++) assert(pixels[i] == 0x00141e28);
    SuiteEmblemRelease(&engine);
}
static void Clipping(void) {
    uint32_t canvas[24*24], full[52*52]; SuiteEmblemEngine engine = {0};
    Fill(full,52*52,background);
    SuiteEmblemDraw(&engine,full,52,52,0,0,52,0.63,pale,shadow);
    const int origins[][2] = {{-19,-11},{8,7},{-40,9},{18,-38},{-51,-51}};
    for (int k = 0; k < 5; k++) {
        int x = origins[k][0], y = origins[k][1];
        Fill(canvas,24*24,background);
        SuiteEmblemDraw(&engine,canvas,24,24,x,y,52,0.63,pale,shadow);
        for (int row = 0; row < 24; row++) for (int col = 0; col < 24; col++) {
            int sx = col-x, sy = row-y;
            uint32_t expected = sx >= 0 && sx < 52 && sy >= 0 && sy < 52 ? full[sy*52+sx] : background;
            assert(canvas[row*24+col] == expected);
        }
    }
    SuiteEmblemRelease(&engine);
}
/* At zero rotation the quarter-pixel bilinear grid covers exactly the 4x4
   source texels under one destination pixel. Use a direct box sum as an exact
   oracle (not the draw sampler), including straight-alpha input and rounding. */
static void PixelFootprint(void) {
    const int sizes[] = {42,48,55,60,72,96,104}; SuiteEmblemEngine engine = {0};
    for (int z = 0; z < 7; z++) {
        int n = sizes[z];
        uint32_t *pixels = malloc((size_t)n*n*sizeof(uint32_t)); assert(pixels);
        Fill(pixels,(size_t)n*n,background);
        SuiteEmblemDraw(&engine,pixels,n,n,0,0,n,0,pale,shadow);
        for (int row = 0; row < n; row++) for (int col = 0; col < n; col++) {
            uint32_t alpha = 0, sum[3] = {0,0,0};
            for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) {
                uint32_t pixel = engine.source[(row*4+j)*engine.sourceSize+col*4+i];
                unsigned a = pixel >> 24; alpha += a;
                for (int k = 0; k < 3; k++) sum[k] += ((pixel>>(8*k))&255)*a;
            }
            for (int k = 0; k < 3; k++) {
                unsigned expected = (sum[k]+((background>>(8*k))&255)*(16*255-alpha)+16*255/2)/(16*255);
                assert(((pixels[row*n+col]>>(8*k))&255) == expected);
            }
        }
        free(pixels);
    }
    SuiteEmblemRelease(&engine);
}
static void QuarterTurns(void) {
    const int n = 55;
    uint32_t base[55*55], rotated[55*55]; SuiteEmblemEngine engine = {0};
    Fill(base,n*n,background);
    SuiteEmblemDraw(&engine,base,n,n,0,0,n,0,RGB(255,255,255),RGB(255,255,255));
    for (int turn = 1; turn <= 4; turn++) {
        Fill(rotated,n*n,background);
        SuiteEmblemDraw(&engine,rotated,n,n,0,0,n,tau*turn/4,RGB(255,255,255),RGB(255,255,255));
        for (int row = 0; row < n; row++) for (int col = 0; col < n; col++) {
            int x = col, y = row;
            for (int i = 0; i < turn; i++) { int old = x; x = y; y = n-1-old; }
            for (int k = 0; k < 3; k++)
                assert(abs((int)((rotated[row*n+col]>>(k*8))&255)-(int)((base[y*n+x]>>(k*8))&255)) <= 1);
        }
    }
    SuiteEmblemRelease(&engine);
}
static void Lifecycle(void) {
    SuiteEmblemEngine engine = {0}; uint32_t pixels[104*104];
    int before = allocations;
    for (int i = 0; i < 24; i++) {
        Fill(pixels,104*104,background);
        SuiteEmblemDraw(&engine,pixels,104,104,26,26,52,tau*i/24,pale,shadow);
        assert(pixels[0] == background && pixels[104*104-1] == background);
    }
    assert(allocations == before+1 && live == 1 && engine.sourceSize == 52*4);
    SuiteEmblemEnsure(&engine,104,pale,shadow);
    assert(allocations == before+2 && live == 1 && engine.sourceSize == 104*4);
    COLORREF accent, text;
    SuiteEmblemResolvePalette(RGB(240,240,240),RGB(25,80,180),RGB(20,30,40),&accent,&text);
    SuiteEmblemEnsure(&engine,104,accent,text);
    assert(allocations == before+3 && live == 1 && engine.nearColor == accent && engine.farColor == text);
    SuiteEmblemResolvePalette(RGB(24,27,36),0,0,&accent,&text);
    assert(accent == pale && text == shadow);
    failAllocation = 1;
    SuiteEmblemEnsure(&engine,52,pale,shadow);
    assert(!engine.source && !engine.size && !live);
    Fill(pixels,104*104,background);
    SuiteEmblemDraw(&engine,pixels,104,104,0,0,52,0,pale,shadow);
    for (int i = 0; i < 104*104; i++) assert(pixels[i] == background);
    failAllocation = 0;
    SuiteEmblemEnsure(&engine,52,pale,shadow);
    SuiteEmblemRelease(&engine); SuiteEmblemRelease(&engine); SuiteEmblemRelease(NULL);
    assert(!engine.source && !engine.size && !engine.sourceSize && !engine.nearColor && !engine.farColor && !live);
    const int bounds[] = {8,512,7,513};
    for (int i = 0; i < 4; i++) {
        SuiteEmblemEnsure(&engine,bounds[i],pale,shadow);
        if (i < 2) assert(engine.source && engine.size == bounds[i] && engine.sourceSize == bounds[i]*4 && live == 1);
        else assert(!engine.source && !engine.size && !engine.sourceSize && !live);
    }
    SuiteEmblemRelease(&engine);
    assert(releases > 0);
}
static void Safety(void) {
    uint32_t pixels[16*16]; SuiteEmblemEngine engine = {0};
    const int invalid[] = {INT_MIN,-1,0,7,513,INT_MAX};
    for (int i = 0; i < 6; i++) {
        Fill(pixels,16*16,background);
        SuiteEmblemDraw(&engine,pixels,16,16,0,0,invalid[i],0,pale,shadow);
        for (int j = 0; j < 16*16; j++) assert(pixels[j] == background);
    }
    const int origins[][2] = {{INT_MAX,INT_MAX},{INT_MIN,INT_MIN},{-52,-52},{16,16}};
    for (int i = 0; i < 4; i++) SuiteEmblemDraw(&engine,pixels,16,16,origins[i][0],origins[i][1],52,0,pale,shadow);
    SuiteEmblemDraw(NULL,pixels,16,16,0,0,52,0,pale,shadow);
    SuiteEmblemDraw(&engine,NULL,16,16,0,0,52,0,pale,shadow);
    SuiteEmblemDraw(&engine,pixels,0,16,0,0,52,0,pale,shadow);
    SuiteEmblemDraw(&engine,pixels,16,0,0,0,52,0,pale,shadow);
    SuiteEmblemDraw(&engine,pixels,16,16,0,0,52,NAN,pale,shadow);
    SuiteEmblemDraw(&engine,pixels,16,16,0,0,52,INFINITY,pale,shadow);
    SuiteEmblemDraw(&engine,pixels,16,16,0,0,52,-INFINITY,pale,shadow);
    for (int j = 0; j < 16*16; j++) assert(pixels[j] == background);
    SuiteEmblemRelease(&engine);
}
static unsigned AlphaAt(const uint32_t *pixels,int n,double x,double y) {
    int col = (int)((x+1)*0.5*n), row = (int)((y+1)*0.5*n);
    return pixels[row*n+col] >> 24;
}
static void Geometry(void) {
    uint32_t *pixels = malloc(512*512*sizeof(uint32_t)); assert(pixels);
    SuiteEmblemRasterize(pixels,512,pale,shadow);
    assert(AlphaAt(pixels,512,0.895*0.92,0) > 240); /* outer ring */
    assert(AlphaAt(pixels,512,0.742*0.92,0) > 240); /* unbroken arc */
    assert(AlphaAt(pixels,512,0,-0.742*0.92) == 0); /* twelve-o'clock gap */
    assert(AlphaAt(pixels,512,0,-0.45) == 0);       /* space between spokes */
    assert(AlphaAt(pixels,512,0.049,-0.45) > 240);
    assert(AlphaAt(pixels,512,-0.049,-0.45) > 240);
    assert(AlphaAt(pixels,512,0,0) == 0);           /* triangle cutout */
    assert(AlphaAt(pixels,512,0,0.13) > 240);       /* disc below triangle */
    assert(pixels[0] >> 24 == 0 && pixels[512*512-1] >> 24 == 0);
    assert(SuiteEmblemDibPixel(RGB(17,33,65)) == 0x00112141);
    assert(SuiteEmblemAngleNow(0,30000) == SuiteEmblemAngleNow(30000,30000));
    assert(fabs(SuiteEmblemAngleNow(7500,0)-tau*0.25) < 1e-12);
    assert(fabs(SuiteEmblemAngleNow(1000,4000)-tau*0.25) < 1e-12);
    assert(fabs(SuiteEmblemAngleNow(UINT64_MAX,30000)-((double)(UINT64_MAX % 30000)/30000)*tau) < 1e-12);
    free(pixels);
}
static void Dump(int n,double angle,const char *path,int light) {
    assert(n >= 8 && n <= 512);
    uint32_t *pixels = malloc((size_t)n*n*sizeof(uint32_t)); assert(pixels);
    SuiteEmblemEngine engine = {0};
    Fill(pixels,(size_t)n*n,light ? 0x00eef1f6 : background);
    SuiteEmblemDraw(&engine,pixels,n,n,0,0,n,angle,light ? RGB(30,88,180) : pale,light ? RGB(25,36,52) : shadow);
    FILE *file = fopen(path,"wb"); assert(file);
    fprintf(file,"P6\n%d %d\n255\n",n,n);
    for (int i = 0; i < n*n; i++) { fputc((pixels[i]>>16)&255,file); fputc((pixels[i]>>8)&255,file); fputc(pixels[i]&255,file); }
    assert(fclose(file) == 0); SuiteEmblemRelease(&engine); free(pixels);
}
static void Benchmark(void) {
    const int sizes[] = {52,104,156,208};
    for (int j = 0; j < 4; j++) {
        int n = sizes[j]; uint32_t *pixels = malloc((size_t)n*n*sizeof(uint32_t)); assert(pixels);
        SuiteEmblemEngine engine = {0}; SuiteEmblemEnsure(&engine,n,pale,shadow);
        clock_t start = clock();
        for (int i = 0; i < 120; i++) { Fill(pixels,(size_t)n*n,background); SuiteEmblemDraw(&engine,pixels,n,n,0,0,n,tau*i/600,pale,shadow); }
        printf("render n=%d ms/frame=%.4f\n",n,1000.0*(clock()-start)/CLOCKS_PER_SEC/120);
        SuiteEmblemRelease(&engine); free(pixels);
    }
}
int main(int argc,char **argv) {
    setvbuf(stdout,NULL,_IONBF,0);
    assert(argc >= 2);
    if (!strcmp(argv[1],"quality")) Quality(1);
    else if (!strcmp(argv[1],"centering")) Centering(1);
    else if (!strcmp(argv[1],"stability")) Stability();
    else if (!strcmp(argv[1],"premultiplied")) Premultiplied();
    else if (!strcmp(argv[1],"clipping")) Clipping();
    else if (!strcmp(argv[1],"lifecycle")) Lifecycle();
    else if (!strcmp(argv[1],"quarter-turns")) QuarterTurns();
    else if (!strcmp(argv[1],"pixel-footprint")) PixelFootprint();
    else if (!strcmp(argv[1],"safety")) Safety();
    else if (!strcmp(argv[1],"geometry")) Geometry();
    else if (!strcmp(argv[1],"metrics")) { Quality(0); Centering(0); }
    else if (!strcmp(argv[1],"benchmark")) Benchmark();
    else if (!strcmp(argv[1],"dump")) { assert(argc == 6); Dump(atoi(argv[2]),atof(argv[3]),argv[4],atoi(argv[5])); }
    else { assert(!"unknown case"); }
    assert(!live);
    printf("Suite emblem %s passed\n",argv[1]);
    return 0;
}
