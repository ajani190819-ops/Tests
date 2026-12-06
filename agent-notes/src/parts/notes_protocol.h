/* Bounded flat JSON/opaque-id checks shared by the actual native transport
   and portable fault replays. No HTTP 200, elapsed time or HTML body alone
   proves Saved, Read, a live receiver, or a new wait. */
#ifndef AGENT_NOTES_PROTOCOL_H
#define AGENT_NOTES_PROTOCOL_H

#include <stddef.h>
#include <string.h>
#include <wchar.h>

#define NOTES_MAX_BYTES 64000u
#define NOTES_ID_CAP 80
#define NOTES_BATCH_MAX 8
#define NOTES_RECEIPT_POLL_MAX 4
#define NOTES_WORK_BUDGET_MS 30000ULL
#define NOTES_HOSTED_BASE L"https://ckwxwjorkqlrkiwmfkcp.supabase.co/functions/v1/agent-notes"

static int NotesIdChar(unsigned c) {
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') ||
           (c >= 'a' && c <= 'z') || c == '-' || c == '_';
}

static int NotesIdValid(const char *id, const char *prefix) {
    if (!id || !prefix) return 0;
    size_t n = strlen(id), p = strlen(prefix);
    if (n < p + 16 || n >= NOTES_ID_CAP || strncmp(id, prefix, p)) return 0;
    for (size_t i = p; i < n; i++)
        if (!NotesIdChar((unsigned char)id[i])) return 0;
    return 1;
}

static int NotesReceiptValidW(const wchar_t *id) {
    if (!id || id[0] != L'r' || id[1] != L'_') return 0;
    size_t n = wcslen(id);
    if (n < 18 || n >= NOTES_ID_CAP) return 0;
    for (size_t i = 2; i < n; i++)
        if (!NotesIdChar((unsigned)id[i])) return 0;
    return 1;
}

/* The device credential is pinned to this exact HTTPS service and API paths.
   It is never sent to GitHub discovery, old session hosts or redirect targets. */
static int NotesHostedBase(const wchar_t *link) {
    return link && !wcscmp(link, NOTES_HOSTED_BASE);
}
static int NotesDeviceKeyValid(const wchar_t *key) {
    if (!key || wcslen(key) != 66 || key[0] != L'd' || key[1] != L'_') return 0;
    for (int i = 2; i < 66; i++)
        if (!((key[i] >= L'0' && key[i] <= L'9') || (key[i] >= L'a' && key[i] <= L'f'))) return 0;
    return 1;
}
static int NotesHostedCredentialUrl(const wchar_t *url) {
    size_t n = wcslen(NOTES_HOSTED_BASE);
    if (!url || wcsncmp(url, NOTES_HOSTED_BASE, n)) return 0;
    const wchar_t *path = url + n;
    if (!wcscmp(path, L"/status")) return 1;
    return !wcsncmp(path, L"/receipt/", 9) && NotesReceiptValidW(path + 9);
}

static int NotesTextHasContent(const wchar_t *text) {
    if (!text) return 0;
    for (; *text; text++) {
        unsigned c = (unsigned)*text;
        if (c <= 0x20 || c == 0x7f || c == 0x85 || c == 0xa0 || c == 0x1680 ||
            (c >= 0x2000 && c <= 0x200a) || c == 0x2028 || c == 0x2029 ||
            c == 0x202f || c == 0x205f || c == 0x3000) continue;
        return 1;
    }
    return 0;
}

static int NotesNameValid(const wchar_t *name) {
    if (!name) return 0;
    size_t n = wcslen(name);
    if (n < 12 || n >= 80 || wcscmp(name + n - 4, L".txt")) return 0;
    for (size_t i = 0; i < n - 4; i++)
        if (!NotesIdChar((unsigned)name[i])) return 0;
    return 1;
}

static const char *NotesJsonSpace(const char *p) {
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    return p;
}

/* Consume one JSON string. Escapes are validated when skipping unrelated
   fields, but never accepted for a field that is used as an opaque id. */
static const char *NotesJsonQuoted(const char *p, const char **start,
                                   size_t *length, int *escaped) {
    if (*p != '"') return NULL;
    *start = ++p;
    *escaped = 0;
    while (*p && *p != '"') {
        unsigned char c = (unsigned char)*p++;
        if (c < 0x20) return NULL;
        if (c != '\\') continue;
        *escaped = 1;
        c = (unsigned char)*p++;
        if (!c) return NULL;
        if (c == 'u') {
            for (int i = 0; i < 4; i++) {
                c = (unsigned char)*p;
                if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
                      (c >= 'A' && c <= 'F'))) return NULL;
                p++;
            }
        } else if (!strchr("\"\\/bfnrt", c)) return NULL;
    }
    if (*p != '"') return NULL;
    *length = (size_t)(p - *start);
    return p + 1;
}

enum { NOTES_JSON_STRING = 1, NOTES_JSON_TRUE, NOTES_JSON_FALSE, NOTES_JSON_NULL };

/* Validate the WHOLE flat object, not a substring in an error page or another
   value. Duplicate target fields, nested values, truncation and trailing bytes
   all fail closed. The receiver emits only strings, booleans and null. */
static int NotesJsonField(const char *json, const char *field,
                           char *out, int cap) {
    if (!json || !field || !out || cap < 2) return 0;
    out[0] = '\0';
    const char *p = NotesJsonSpace(json);
    if (*p++ != '{') return 0;
    p = NotesJsonSpace(p);
    int found = 0, type = 0;
    size_t fieldLen = strlen(field);
    if (*p == '}') return 0;
    for (int fields = 0; fields < 32; fields++) {
        const char *key, *value = NULL;
        size_t keyLen, valueLen = 0;
        int keyEscaped, escaped = 0, thisType;
        p = NotesJsonQuoted(p, &key, &keyLen, &keyEscaped);
        if (!p || keyEscaped) return 0;
        p = NotesJsonSpace(p);
        if (*p++ != ':') return 0;
        p = NotesJsonSpace(p);
        if (*p == '"') {
            p = NotesJsonQuoted(p, &value, &valueLen, &escaped);
            if (!p) return 0;
            thisType = NOTES_JSON_STRING;
        } else if (!strncmp(p, "true", 4)) {
            p += 4; thisType = NOTES_JSON_TRUE;
        } else if (!strncmp(p, "false", 5)) {
            p += 5; thisType = NOTES_JSON_FALSE;
        } else if (!strncmp(p, "null", 4)) {
            p += 4; thisType = NOTES_JSON_NULL;
        } else return 0;
        if (keyLen == fieldLen && !memcmp(key, field, keyLen)) {
            if (found || escaped || valueLen >= (size_t)cap) return 0;
            found = 1;
            type = thisType;
            if (value) { memcpy(out, value, valueLen); out[valueLen] = '\0'; }
        }
        p = NotesJsonSpace(p);
        if (*p == '}') return *NotesJsonSpace(p + 1) == '\0' && found ? type : 0;
        if (*p++ != ',') return 0;
        p = NotesJsonSpace(p);
    }
    return 0;
}

static int JsonStringField(const char *json, const char *field, char *out, int cap) {
    return NotesJsonField(json, field, out, cap) == NOTES_JSON_STRING && out[0];
}

static int JsonFieldEquals(const char *json, const char *field, const char *want) {
    char got[96];
    return JsonStringField(json, field, got, sizeof(got)) && !strcmp(got, want);
}

static int NotesSavedReply(const char *json, char *receipt, int cap) {
    return JsonFieldEquals(json, "state", "saved") &&
           JsonStringField(json, "receipt_id", receipt, cap) &&
           NotesIdValid(receipt, "r_");
}

static int NotesReadReply(const char *json, const char *expected) {
    char id[NOTES_ID_CAP];
    return NotesIdValid(expected, "r_") &&
           JsonFieldEquals(json, "state", "read") &&
           JsonStringField(json, "receipt_id", id, sizeof(id)) && !strcmp(id, expected);
}

static int NotesWaitingReply(const char *json, char *waitId, int cap) {
    char unused[2];
    int type = NotesJsonField(json, "waiting", unused, sizeof(unused));
    waitId[0] = '\0';
    if (type == NOTES_JSON_FALSE) return 0;
    if (type != NOTES_JSON_TRUE || !JsonStringField(json, "wait_id", waitId, cap) ||
        !NotesIdValid(waitId, "w_")) return -1;
    return 1;
}

/* Pending codes are display-only, not device secrets. Invalid replies cannot
   authorize a post, even when an unrelated waiting field looks valid. */
static int NotesPairReply(const char *json, char *code, int cap) {
    char unused[2];
    int type = NotesJsonField(json, "paired", unused, sizeof(unused));
    if (!code || cap < 13) return -1;
    code[0] = '\0';
    if (NotesJsonField(json, "pair_code", code, cap) != NOTES_JSON_STRING) return -1;
    if (type == NOTES_JSON_TRUE) return code[0] ? -1 : 1;
    if (type != NOTES_JSON_FALSE || strlen(code) != 12) return -1;
    for (int i = 0; i < 12; i++)
        if (!((code[i] >= '0' && code[i] <= '9') || (code[i] >= 'A' && code[i] <= 'F'))) return -1;
    return 0;
}

static int NotesHealthReplyOk(const char *text) {
    if (!text) return 0;
    text = NotesJsonSpace(text);
    return text[0] == 'o' && text[1] == 'k' && !*NotesJsonSpace(text + 2);
}
#endif
