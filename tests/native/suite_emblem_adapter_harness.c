/* Compare each migrated production adapter with the canonical renderer.
   Only host colours and GetTickCount64 are fake; no Windows/device I/O. */
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
typedef uint32_t COLORREF;
typedef uint64_t ULONGLONG;
#define RGB(r,g,b) ((COLORREF)((r) | ((g) << 8) | ((b) << 16)))
#define GetRValue(c) ((int)((c) & 255))
#define GetGValue(c) ((int)(((c) >> 8) & 255))
#define GetBValue(c) ((int)(((c) >> 16) & 255))
#define COL_BG RGB(24,27,36)
#define COL_ACCENT RGB(56,189,248)
#define COL_TEXT RGB(236,239,246)
#define COL_TXT COL_TEXT
static ULONGLONG clockMs;
static ULONGLONG GetTickCount64(void) { return clockMs; }
#include "../../shared/win32/suite_emblem.c"
#include "emblem_adapter_under_test.h"

int main(void) {
    const int scenarios[][5] = {{80,64,13,6,52},{140,120,7,9,104},{40,38,-11,-8,52}};
    const ULONGLONG times[] = {0,5100,7500,29800};
    SuiteEmblemEngine expected = {0};
    COLORREF nearColor, farColor;
    SuiteEmblemResolvePalette(COL_BG,COL_ACCENT,COL_TEXT,&nearColor,&farColor);
    for (int j = 0; j < 3; j++) {
        int w=scenarios[j][0], h=scenarios[j][1], x=scenarios[j][2], y=scenarios[j][3], size=scenarios[j][4];
        size_t bytes = (size_t)w*h*sizeof(uint32_t);
        uint32_t *actual = malloc(bytes), *reference = malloc(bytes);
        assert(actual && reference);
        const uint32_t *cache = NULL;
        for (int frame = 0; frame < 4; frame++) {
            for (int i = 0; i < w*h; i++) actual[i] = reference[i] = SuiteEmblemDibPixel(COL_BG);
            clockMs = times[frame];
            ADAPTER_DRAW(actual,w,h,x,y,size);
            SuiteEmblemDraw(&expected,reference,w,h,x,y,size,
                            SuiteEmblemAngleNow(clockMs,30000),nearColor,farColor);
            assert(memcmp(actual,reference,bytes) == 0);
            assert(ADAPTER_CONTEXT.source && ADAPTER_CONTEXT.size == size);
            assert(ADAPTER_CONTEXT.sourceSize == size*4);
            if (frame) assert(ADAPTER_CONTEXT.source == cache);
            cache = ADAPTER_CONTEXT.source;
        }
        free(actual); free(reference);
    }
    ADAPTER_RELEASE(); ADAPTER_RELEASE();
    assert(!ADAPTER_CONTEXT.source && !ADAPTER_CONTEXT.size && !ADAPTER_CONTEXT.sourceSize);
    SuiteEmblemRelease(&expected);
    return 0;
}
