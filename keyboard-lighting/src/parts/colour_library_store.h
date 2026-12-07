/* Bounded, versioned, ASCII library; names are UTF-16 hex, not executable text.
   Independent of whole-look presets, picker boxes, sensors and calibration.
   The only disk write is the app's existing same-directory atomic replacement. */
#ifndef PRISM_COLOUR_LIBRARY_STORE_H
#define PRISM_COLOUR_LIBRARY_STORE_H
#define COLOUR_LIBRARY_MAX 32
#define COLOUR_NAME_MAX 48
#define COLOUR_LIBRARY_BYTES 32768

typedef struct {
    wchar_t name[COLOUR_NAME_MAX];
    int count;                       /* one colour, or 2..8 palette stops */
    COLORREF colours[8];
    double widths[8];
} SavedColour;
typedef struct { SavedColour entry[COLOUR_LIBRARY_MAX]; } ColourLibrary;
enum { LIBRARY_OK, LIBRARY_IO, LIBRARY_FULL, LIBRARY_NAME, LIBRARY_CHANGED };

static BOOL ColourName(wchar_t *out, const wchar_t *in) {
    size_t n = 0;
    while (n < COLOUR_NAME_MAX && in[n]) n++;
    if (n == COLOUR_NAME_MAX) return FALSE;
    while (n && (in[n-1] == L' ' || in[n-1] == L'\t')) n--;
    while (n && (*in == L' ' || *in == L'\t')) { in++; n--; }
    if (!n || n >= COLOUR_NAME_MAX) return FALSE;
    for (size_t i = 0; i < n; i++) {
        unsigned c = (unsigned)in[i];
        if (c < 32 || (c >= 127 && c <= 159) || c > 65535) return FALSE;
        if (c >= 0xD800 && c <= 0xDBFF) {
            if (++i >= n || (unsigned)in[i] < 0xDC00 || (unsigned)in[i] > 0xDFFF) return FALSE;
        } else if (c >= 0xDC00 && c <= 0xDFFF) return FALSE;
    }
    memmove(out, in, n * sizeof(*out)); out[n] = 0;
    return TRUE;
}

static BOOL ValidSavedColour(const SavedColour *e) {
    wchar_t name[COLOUR_NAME_MAX];
    if (!ColourName(name, e->name) || wcscmp(name, e->name) || e->count < 1 || e->count > 8) return FALSE;
    for (int c = 0; c < e->count; c++) {
        if ((e->colours[c] & 0xFF000000u) || !isfinite(e->widths[c]) ||
            e->widths[c] < 0.25 || e->widths[c] > 4.0) return FALSE;
    }
    return TRUE;
}

static int ColourHex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* Accidental corruption/truncation detection, not a security signature. */
static uint32_t ColourLibraryCheck(const char *data, size_t len) {
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < len; i++) hash = (hash ^ (unsigned char)data[i]) * 16777619u;
    return hash;
}

/* All-or-nothing. A corrupt/newer file is not an empty library to overwrite. */
static BOOL ParseColourLibrary(const char *data, size_t len, ColourLibrary *out) {
    if (!data || !out || len < 15 || len > COLOUR_LIBRARY_BYTES || memcmp(data, "PCL1\n", 5) || memchr(data, 0, len)) return FALSE;
    if (data[len-10] != '!' || data[len-1] != '\n') return FALSE;
    uint32_t expected = 0;
    for (size_t i = len-9; i < len-1; i++) {
        int h = ColourHex(data[i]);
        if (h < 0) return FALSE;
        expected = expected * 16u + (unsigned)h;
    }
    if (ColourLibraryCheck(data, len-10) != expected) return FALSE;
    len -= 10;
    char *copy = (char *)malloc(len + 1);
    if (!copy) return FALSE;
    memcpy(copy, data, len); copy[len] = 0;
    ColourLibrary parsed; ZeroMemory(&parsed, sizeof(parsed));
    BOOL ok = TRUE;
    char *line = copy + 5;
    while (*line && ok) {
        char *end = strchr(line, '\n');
        if (!end) { ok = FALSE; break; }
        *end = 0;
        char *name = strchr(line, '\t');
        if (!name || name == line) { ok = FALSE; break; }
        *name++ = 0;
        char *stops = strchr(name, '\t');
        if (!stops) { ok = FALSE; break; }
        *stops++ = 0;
        int slot = 0;
        for (const char *p = line; *p; p++) {
            if (*p < '0' || *p > '9' || slot >= COLOUR_LIBRARY_MAX) { ok = FALSE; break; }
            slot = slot * 10 + (*p - '0');
        }
        if (!ok || slot >= COLOUR_LIBRARY_MAX || parsed.entry[slot].name[0]) { ok = FALSE; break; }
        SavedColour *e = &parsed.entry[slot];
        size_t chars = strlen(name);
        if (!chars || chars % 4 || chars / 4 >= COLOUR_NAME_MAX) { ok = FALSE; break; }
        for (size_t c = 0; c < chars / 4 && ok; c++) {
            unsigned value = 0;
            for (int h = 0; h < 4; h++) {
                int v = ColourHex(name[c*4+(size_t)h]);
                if (v < 0) { ok = FALSE; break; }
                value = value * 16 + (unsigned)v;
            }
            if (!value) ok = FALSE;
            e->name[c] = (wchar_t)value;
        }
        while (*stops && ok) {
            if (e->count == 8) { ok = FALSE; break; }
            char *next = strchr(stops, ';');
            if (next) { *next++ = 0; if (!*next) { ok = FALSE; break; } }
            if (strlen(stops) < 8 || stops[6] != ',') { ok = FALSE; break; }
            unsigned rgb = 0;
            for (int h = 0; h < 6; h++) {
                int v = ColourHex(stops[h]);
                if (v < 0) { ok = FALSE; break; }
                rgb = rgb * 16 + (unsigned)v;
            }
            char *after = NULL;
            double width = strtod(stops + 7, &after);
            if (after == stops + 7 || *after) { ok = FALSE; break; }
            e->colours[e->count] = RGB((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255);
            e->widths[e->count++] = width;
            if (!next) break;
            stops = next;
        }
        if (!ValidSavedColour(e)) ok = FALSE;
        for (int s = 0; s < COLOUR_LIBRARY_MAX && ok; s++) {
            if (s != slot && parsed.entry[s].name[0] && !_wcsicmp(e->name, parsed.entry[s].name)) ok = FALSE;
        }
        line = end + 1;
    }
    free(copy);
    if (ok) *out = parsed;
    return ok;
}

static char *FormatColourLibrary(const ColourLibrary *lib) {
    char *text = (char *)malloc(COLOUR_LIBRARY_BYTES + 1);
    if (!text) return NULL;
    size_t at = 5;
    memcpy(text, "PCL1\n", 6);
    for (int s = 0; s < COLOUR_LIBRARY_MAX; s++) {
        const SavedColour *e = &lib->entry[s];
        if (!e->name[0]) continue;
        if (!ValidSavedColour(e)) { free(text); return NULL; }
#define COLOUR_APPEND(...) do { \
    int added = snprintf(text + at, COLOUR_LIBRARY_BYTES + 1 - at, __VA_ARGS__); \
    if (added < 0 || (size_t)added > COLOUR_LIBRARY_BYTES - at) { free(text); return NULL; } \
    at += (size_t)added; \
} while (0)
        COLOUR_APPEND("%d\t", s);
        for (int c = 0; e->name[c]; c++) COLOUR_APPEND("%04X", (unsigned)e->name[c]);
        COLOUR_APPEND("\t");
        for (int c = 0; c < e->count; c++) {
            COLOUR_APPEND("%s%02X%02X%02X,%.17g", c ? ";" : "", (unsigned)GetRValue(e->colours[c]),
                          (unsigned)GetGValue(e->colours[c]), (unsigned)GetBValue(e->colours[c]), e->widths[c]);
        }
        COLOUR_APPEND("\n");
#undef COLOUR_APPEND
    }
    uint32_t check = ColourLibraryCheck(text, at);
    int added = snprintf(text + at, COLOUR_LIBRARY_BYTES + 1 - at, "!%08X\n", (unsigned)check);
    if (added != 10 || (size_t)added > COLOUR_LIBRARY_BYTES - at) { free(text); return NULL; }
    return text;
}

/* The Hub vault reuses only the bounded portable format, never device I/O. */
#ifndef PRISM_COLOUR_FORMAT_ONLY
static BOOL ColourLibraryPath(wchar_t *path) {
    int n = _snwprintf(path, MAX_PATH, L"%s\\colour-library.txt", g_cfgDir);
    return n >= 0 && n < MAX_PATH;
}

static BOOL LoadColourLibrary(ColourLibrary *lib) {
    wchar_t path[MAX_PATH];
    if (!ColourLibraryPath(path)) return FALSE;
    DWORD len = 0;
    char *text = ReadFileUtf8(path, &len);
    if (!text) {
        if (FileExistsW(path)) return FALSE; /* unreadable != missing */
        ZeroMemory(lib, sizeof(*lib)); return TRUE;
    }
    BOOL ok = ParseColourLibrary(text, len, lib);
    free(text); return ok;
}

static BOOL SameSavedColour(const SavedColour *a, const SavedColour *b) {
    if (a->count < 0 || a->count > 8 || wcscmp(a->name, b->name) || a->count != b->count) return FALSE;
    for (int c = 0; c < a->count; c++) {
        if (a->colours[c] != b->colours[c] || a->widths[c] != b->widths[c]) return FALSE;
    }
    return TRUE;
}

/* slot=-1 creates in a FREE slot only. Existing entries require the exact
   snapshot last shown as of the fresh read; retain unrelated edits on disk.
   NULL wanted deletes. No optimistic memory update after a failed disk write. */
static int StoreColourLibrary(ColourLibrary *view, int *slot, const SavedColour *wanted) {
    ColourLibrary latest;
    if (!LoadColourLibrary(&latest)) return LIBRARY_IO;
    if (wanted && !ValidSavedColour(wanted)) return LIBRARY_NAME;
    int target = *slot;
    if (target < 0) {
        if (!wanted) return LIBRARY_NAME;
        for (target = 0; target < COLOUR_LIBRARY_MAX; target++) if (!latest.entry[target].name[0]) break;
        if (target == COLOUR_LIBRARY_MAX) return LIBRARY_FULL;
    } else if (target >= COLOUR_LIBRARY_MAX || !view->entry[target].name[0] ||
               !SameSavedColour(&view->entry[target], &latest.entry[target])) return LIBRARY_CHANGED;
    if (wanted) {
        for (int s = 0; s < COLOUR_LIBRARY_MAX; s++) {
            if (s != target && latest.entry[s].name[0] && !_wcsicmp(wanted->name, latest.entry[s].name)) return LIBRARY_NAME;
        }
        latest.entry[target] = *wanted;
    } else ZeroMemory(&latest.entry[target], sizeof(latest.entry[target]));
    char *text = FormatColourLibrary(&latest);
    wchar_t path[MAX_PATH];
    BOOL ok = text && ColourLibraryPath(path) && WriteAtomicUtf8(path, text);
    free(text);
    if (!ok) return LIBRARY_IO;
    *view = latest; *slot = wanted ? target : -1;
    return LIBRARY_OK;
}

static BOOL CaptureLibraryColour(SavedColour *e, const GroupCfg *group, int band) {
    if (group->swatchCount < 1 || group->swatchCount > 8 || band < -1 || band >= group->swatchCount) return FALSE;
    ZeroMemory(e, sizeof(*e));
    e->count = band < 0 ? group->swatchCount : 1;
    for (int c = 0; c < e->count; c++) {
        int source = band < 0 ? c : band;
        e->colours[c] = group->swatches[source];
        e->widths[c] = band < 0 ? group->widths[source] : 1.0;
    }
    return TRUE;
}

static BOOL ApplyLibraryColour(const SavedColour *e, GroupCfg *group, int band) {
    if (!ValidSavedColour(e)) return FALSE;
    if (e->count == 1) {
        if (group->swatchCount < 1 || group->swatchCount > 8 || band < 0 || band >= group->swatchCount) return FALSE;
        group->swatches[band] = e->colours[0];
    } else {
        group->swatchCount = e->count;
        for (int c = 0; c < e->count; c++) { group->swatches[c] = e->colours[c]; group->widths[c] = e->widths[c]; }
    }
    return TRUE;
}
#endif /* !PRISM_COLOUR_FORMAT_ONLY */
#endif
