/* Placement/palette only: the shared engine owns rendering and caching. */
static SuiteEmblemEngine g_bluetoothGuardEmblem = { 0 };

static void DrawWayfinderEmblem(uint32_t *pixels, int width, int height,
                                int x, int y, int size) {
    COLORREF nearColor, farColor;
    SuiteEmblemResolvePalette(COL_BG, COL_ACCENT, COL_TEXT, &nearColor, &farColor);
    SuiteEmblemDraw(&g_bluetoothGuardEmblem, pixels, width, height, x, y, size,
                    SuiteEmblemAngleNow(GetTickCount64(), 30000ULL),
                    nearColor, farColor);
}

static void ReleaseBluetoothGuardEmblem(void) {
    SuiteEmblemRelease(&g_bluetoothGuardEmblem);
}

