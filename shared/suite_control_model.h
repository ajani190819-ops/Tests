/* Hub v3: bounded local control messages, not a shell or public-feed protocol. */
#ifndef TESTS_SUITE_CONTROL_MODEL_H
#define TESTS_SUITE_CONTROL_MODEL_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#define SC_MAGIC UINT32_C(0x33434854)
#define SC_VERSION 1u
#define SC_TEXT 4096
#define SC_ROWS 160u
#define SC_TIMER 0x3c30u
#define SC_TIMEOUT_MS 2000u
#define SC_NO_ROW (-1)
enum { SC_DNS=1, SC_LIGHTING, SC_AUDIO, SC_WEATHER, SC_NOTES };
enum { SC_GET, SC_REFRESH, SC_PRIMARY, SC_SECONDARY, SC_VALUE,
       SC_MUTE, SC_SELECT, SC_NOTE, SC_TEST, SC_APPLY, SC_EFFECT, SC_ENABLE, SC_SPEED };
enum { SC_OK, SC_INVALID, SC_DENIED, SC_STALE, SC_FAILED, SC_UNSUPPORTED };
enum { SC_PEER_HUB=1, SC_PEER_ADMIN_APP=2 };
enum { SC_ENDPOINT=1, SC_SESSION, SC_PLACE, SC_HISTORY, SC_LIGHT, SC_EFFECT_ROW, SC_DNS_ROW, SC_FORECAST };
enum { SC_ON=1, SC_BUSY=2, SC_CHOSEN=4, SC_PENDING=8, SC_PAUSED=16 };
typedef struct {
    uint32_t magic, version, bytes, app;
    uint32_t op;
    int32_t row, value;
    uint32_t reserved, pid, flags;
    uint64_t session, generation, sequence, expires;
    char text[SC_TEXT];
} ScRequest;
typedef struct {
    int32_t id;
    uint32_t kind;
    int32_t value;
    uint32_t flags;
    int32_t choice, extra;
    uint32_t reserved;
    char label[192], detail[256];
} ScRow;
typedef struct {
    uint32_t magic, version, bytes, app, pid, status, flags, count, total;
    int32_t value, value2;
    uint32_t reserved;
    uint64_t session, generation, sequence;
    char title[128], summary[1024];
    ScRow rows[SC_ROWS];
} ScSnapshot;
_Static_assert(sizeof(ScRequest)==4168, "control request ABI");
_Static_assert(sizeof(ScRow)==476, "control row ABI");
_Static_assert(sizeof(ScSnapshot)==77384, "control snapshot ABI");

static inline int ScUtf8(const char *s, size_t cap) {
    size_t i=0;
    while (i<cap && s[i]) {
        unsigned c=(unsigned char)s[i++], n, low=0x80, high=0xbf;
        if (c<0x80) continue;
        if (c>=0xc2 && c<=0xdf) n=1;
        else if (c>=0xe0 && c<=0xef) {
            n=2; if (c==0xe0) low=0xa0; if (c==0xed) high=0x9f;
        } else if (c>=0xf0 && c<=0xf4) {
            n=3; if (c==0xf0) low=0x90; if (c==0xf4) high=0x8f;
        } else return 0;
        if (n>cap-i) return 0;
        unsigned first=(unsigned char)s[i++];
        if (first<low || first>high) return 0;
        while (--n) { unsigned b=(unsigned char)s[i++]; if (b<0x80 || b>0xbf) return 0; }
    }
    return i<cap;
}
static inline uint64_t ScHash(uint64_t h, const void *data, size_t n) {
    const unsigned char *p=(const unsigned char *)data;
    for (size_t i=0;i<n;i++) { h^=p[i]; h*=UINT64_C(1099511628211); }
    return h ? h : 1;
}
static inline const ScRow *ScFindRow(const ScSnapshot *s, int32_t id) {
    if (s->count>SC_ROWS) return NULL;
    for (uint32_t i=0;i<s->count;i++) if (s->rows[i].id==id) return &s->rows[i];
    return NULL;
}
static inline int ScTimely(const ScRequest *q, uint64_t now) {
    return q && q->expires>=now && q->expires-now<=SC_TIMEOUT_MS;
}
static inline int ScInterval(int v) {
    return v==0 || v==15 || v==30 || v==60 || v==120 || v==300;
}
/* Policy is also executed by the app on its UI thread before any side effect.
   Ordinary Hub peers can only READ an elevated Pilot. Its own elevated,
   same-image command helper preserves the existing explicit UAC boundary. */
static inline uint32_t ScPolicy(const ScRequest *q, const ScSnapshot *s, uint32_t peer) {
    if (!q || !s || q->magic!=SC_MAGIC || q->version!=SC_VERSION ||
        q->bytes!=sizeof(*q) || q->app!=s->app || q->pid!=s->pid ||
        q->session!=s->session || !q->sequence || !q->expires || q->reserved || q->flags ||
        !ScUtf8(q->text,sizeof(q->text))) return SC_INVALID;
    if (!(peer&(SC_PEER_HUB|SC_PEER_ADMIN_APP))) return SC_DENIED;
    if (q->op==SC_GET)
        return q->row==SC_NO_ROW && !q->value && !q->generation && !q->text[0] ? SC_OK : SC_INVALID;
    if (!q->generation || q->generation!=s->generation) return SC_STALE;
    if (q->text[0]) return SC_INVALID;
    if (q->app==SC_DNS) {
        if (!(peer&SC_PEER_ADMIN_APP)) return SC_DENIED;
        if (q->row!=SC_NO_ROW) return SC_INVALID;
        if (q->op==SC_PRIMARY && (q->value==0 || q->value==1)) return SC_OK;
        if (q->op==SC_SECONDARY && ScInterval(q->value)) return SC_OK;
        if ((q->op==SC_TEST || q->op==SC_APPLY) && !q->value) return SC_OK;
        return SC_INVALID;
    }
    if (!(peer&SC_PEER_HUB)) return SC_DENIED;
    if (q->app==SC_LIGHTING && q->op==SC_PRIMARY)
        return q->row==SC_NO_ROW && q->value>=0 && q->value<=1000 ? SC_OK : SC_INVALID;
    if ((q->app==SC_AUDIO || q->app==SC_WEATHER) && q->op==SC_REFRESH)
        return q->row==SC_NO_ROW && !q->value ? SC_OK : SC_INVALID;
    const ScRow *row=ScFindRow(s,q->row);
    if (!row) return SC_STALE;
    if (q->app==SC_AUDIO && (row->kind==SC_ENDPOINT || row->kind==SC_SESSION)) {
        if (q->op==SC_VALUE && row->value>=0 && q->value>=0 && q->value<=1000) return SC_OK;
        if (q->op==SC_MUTE && row->value>=0 && (q->value==0 || q->value==1)) return SC_OK;
        if (q->op==SC_SELECT && row->kind==SC_ENDPOINT && !(row->flags&SC_PAUSED) && !q->value) return SC_OK;
    }
    if (q->app==SC_WEATHER && row->kind==SC_PLACE && q->op==SC_SELECT && !q->value) return SC_OK;
    if (q->app==SC_LIGHTING && row->kind==SC_LIGHT) {
        if (q->op==SC_VALUE && q->value>=0 && q->value<=100) return SC_OK;
        if (q->op==SC_ENABLE && (q->value==0 || q->value==1)) return SC_OK;
        if (q->op==SC_SPEED && q->value>=1 && q->value<=50) return SC_OK;
        const ScRow *effect=ScFindRow(s,q->value);
        if (q->op==SC_EFFECT && effect && effect->kind==SC_EFFECT_ROW) return SC_OK;
    }
    return SC_INVALID;
}
static inline int ScReplyValid(const ScSnapshot *s, const ScRequest *q) {
    if (!s || !q || s->magic!=SC_MAGIC || s->version!=SC_VERSION ||
        s->bytes!=sizeof(*s) || s->app!=q->app || s->pid!=q->pid ||
        s->session!=q->session || s->sequence!=q->sequence || !s->generation ||
        s->status>SC_UNSUPPORTED || s->count>SC_ROWS || s->total<s->count || s->reserved ||
        (s->flags&~(SC_ON|SC_BUSY|SC_CHOSEN|SC_PENDING|SC_PAUSED)) ||
        !ScUtf8(s->title,sizeof(s->title)) || !ScUtf8(s->summary,sizeof(s->summary))) return 0;
    for (uint32_t i=0;i<s->count;i++) {
        const ScRow *r=&s->rows[i];
        if (r->reserved || r->kind<SC_ENDPOINT || r->kind>SC_FORECAST ||
            (r->flags&~(SC_ON|SC_BUSY|SC_CHOSEN|SC_PENDING|SC_PAUSED)) ||
            !ScUtf8(r->label,sizeof(r->label)) || !ScUtf8(r->detail,sizeof(r->detail))) return 0;
        for (uint32_t k=0;k<i;k++) if (s->rows[k].id==r->id) return 0;
    }
    return 1;
}
#endif
