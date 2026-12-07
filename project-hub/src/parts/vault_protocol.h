#ifndef HUB_VAULT_PROTOCOL_H
#define HUB_VAULT_PROTOCOL_H
/* Closed, bounded portable formats. No paths, credentials, sensors, calibration,
   DNS changes, update sources or hardware mappings can enter a snapshot. */
#define HV_BYTES 32768
#define HV_VERSIONS 64
#define HV_SETTINGS 1
#define HV_COLOURS 2

typedef struct { int hold, balance, smooth; } HvSettings;
typedef struct { char id[33], when[21]; int kind; } HvVersion;

static int HvHexId(const char *s, size_t n) {
    if (!s || strlen(s) != n) return 0;
    for (size_t i = 0; i < n; i++)
        if (!((s[i] >= '0' && s[i] <= '9') || (s[i] >= 'a' && s[i] <= 'f'))) return 0;
    return 1;
}
static int HvKey(const char *s) {
    return s && strlen(s) == 66 && s[0] == 'v' && s[1] == '_' && HvHexId(s + 2, 64);
}
static int HvFormatSettings(const HvSettings *s, char *out, size_t cap) {
    if (!s || !out || s->hold < 0 || s->hold > 2 || (s->balance != 0 && s->balance != 1) ||
        (s->smooth != 0 && s->smooth != 1)) return 0;
    int n = snprintf(out, cap, "HUBSET1\nhold=%d\nbalance=%d\nsmooth=%d\n", s->hold, s->balance, s->smooth);
    return n > 0 && (size_t)n < cap;
}
static int HvParseSettings(const char *text, size_t len, HvSettings *out) {
    static const char shape[] = "HUBSET1\nhold=0\nbalance=0\nsmooth=0\n";
    if (!text || !out || len != sizeof(shape) - 1 || memchr(text, 0, len)) return 0;
    char checked[sizeof(shape)]; memcpy(checked, text, len); checked[len] = 0;
    HvSettings s = { text[13] - '0', text[23] - '0', text[32] - '0' };
    /* The canonical formatter also rejects out-of-range values and any extra field. */
    char canonical[96];
    if (!HvFormatSettings(&s, canonical, sizeof(canonical)) || strcmp(checked, canonical)) return 0;
    *out = s; return 1;
}
static int HvReady(const char *text, char pair[13]) {
    pair[0] = 0;
    if (!strcmp(text, "HVS1\nready\n")) return 1;
    if (strlen(text) != 23 || memcmp(text, "HVS1\npair ", 10) || text[22] != '\n') return 0;
    for (int i = 0; i < 12; i++) {
        char c = text[10+i];
        if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F'))) return 0;
        pair[i] = c;
    }
    pair[12] = 0; return 2;
}
static int HvSaved(const char *text, char id[33]) {
    if (strlen(text) != 38 || memcmp(text, "HVI1\n", 5) || text[37] != '\n') return 0;
    memcpy(id, text + 5, 32); id[32] = 0;
    return HvHexId(id, 32);
}
static int HvHistory(const char *text, HvVersion out[HV_VERSIONS], int *count) {
    if (!text || strlen(text) > HV_BYTES || strncmp(text, "HVL1\n", 5)) return 0;
    HvVersion parsed[HV_VERSIONS]; int n = 0;
    const char *p = text + 5;
    while (*p) {
        const char *end = strchr(p, '\n');
        if (!end || n == HV_VERSIONS || end - p != 55 || p[32] != '\t' || p[53] != '\t' ||
            (p[54] != 's' && p[54] != 'c')) return 0;
        HvVersion *v = &parsed[n];
        memcpy(v->id, p, 32); v->id[32] = 0;
        if (!HvHexId(v->id, 32)) return 0;
        for (int i = 0; i < n; i++) if (!strcmp(v->id, parsed[i].id)) return 0;
        memcpy(v->when, p + 33, 20); v->when[20] = 0;
        for (int i = 0; i < 20; i++) {
            char expected = i == 4 || i == 7 ? '-' : i == 10 ? 'T' : i == 13 || i == 16 ? ':' : i == 19 ? 'Z' : 0;
            if (expected ? v->when[i] != expected : (v->when[i] < '0' || v->when[i] > '9')) return 0;
        }
        v->kind = p[54] == 's' ? HV_SETTINGS : HV_COLOURS;
        p = end + 1; n++;
    }
    memcpy(out, parsed, (size_t)n * sizeof(*out)); *count = n; return 1;
}

/* Imports only new names. Existing same-name palettes must be identical;
   differing names or capacity conflicts refuse the ENTIRE import. */
static int HvMergeColours(const ColourLibrary *local, const ColourLibrary *incoming,
                          ColourLibrary *out, int *added) {
    ColourLibrary merged = *local; int count = 0;
    for (int i = 0; i < COLOUR_LIBRARY_MAX; i++) {
        const SavedColour *e = &incoming->entry[i];
        if (!e->name[0]) continue;
        if (!ValidSavedColour(e)) return 0;
        int match = -1, slot = -1;
        for (int j = 0; j < COLOUR_LIBRARY_MAX; j++) {
            const SavedColour *old = &merged.entry[j];
            if (!old->name[0]) { if (slot < 0) slot = j; continue; }
            if (!_wcsicmp(old->name, e->name)) { match = j; break; }
        }
        if (match >= 0) {
            const SavedColour *old = &merged.entry[match];
            if (old->count != e->count) return 0;
            for (int c = 0; c < e->count; c++)
                if (old->colours[c] != e->colours[c] || old->widths[c] != e->widths[c]) return 0;
        } else {
            if (slot < 0) return 0;
            merged.entry[slot] = *e; count++;
        }
    }
    *out = merged; *added = count; return 1;
}
#endif
