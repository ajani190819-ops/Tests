#ifndef HUB_PROJECT_MODEL_H
#define HUB_PROJECT_MODEL_H
/* Bounded, inert public metadata. No Win32, I/O, commands or URL evaluation.
   Parse into a candidate; publish only after HpCanAccept. Strings are UTF-8. */
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define HP_MAX_BYTES 262144u
#define HP_MAX_TASKS 96
#define HP_MAX_RELEASES 64
#define HP_MAX_CHANGES 384
#define HP_MAX_STEPS 12
#define HP_MAX_DRAFTS 24
#define HP_ID 64
#define HP_TITLE 192
#define HP_TEXT 768

typedef struct {
    char id[HP_ID], title[HP_TITLE], stage[24], state[24];
    int percent;
    uint64_t updated;
    char last[HP_TEXT], next[HP_TEXT];
} HpRequest;
typedef struct { char label[HP_TITLE], state[16]; } HpStep;
typedef struct {
    char id[HP_ID], category[64], state[24], stage[96];
    int percent, order, categoryOrder;
    char title[HP_TITLE], last[HP_TEXT], next[HP_TEXT];
} HpTask;
typedef struct { char id[HP_ID], date[11], version[40], title[HP_TITLE], state[24]; } HpRelease;
typedef struct { char release[HP_ID], app[64], kind[16], text[HP_TEXT]; } HpChange;
typedef struct {
    char branch[64];
    uint64_t revision, published;
    HpRequest request;
    HpStep steps[HP_MAX_STEPS]; int stepCount;
    HpTask tasks[HP_MAX_TASKS]; int taskCount;
    HpRelease releases[HP_MAX_RELEASES]; int releaseCount;
    HpChange changes[HP_MAX_CHANGES]; int changeCount;
} HpFeed;
typedef struct { char id[HP_ID]; int rank, pinned; } HpPreference;
typedef struct { char id[HP_ID], title[HP_TITLE]; } HpDraft;
typedef struct {
    char branch[64];
    HpPreference items[HP_MAX_TASKS + HP_MAX_DRAFTS]; int count;
    HpDraft drafts[HP_MAX_DRAFTS]; int draftCount;
    uint64_t nextDraft;
} HpLocal;

static inline int HpOneOf(const char *s, const char *set) {
    size_t n = strlen(s);
    for (const char *p = set; *p;) {
        const char *end = strchr(p, '|');
        if (!end) end = p + strlen(p);
        if ((size_t)(end - p) == n && !memcmp(s, p, n)) return 1;
        p = *end ? end + 1 : end;
    }
    return 0;
}
static inline int HpUtf8(const char *s, size_t n) {
    /* Reject controls, overlongs, lone continuations/surrogates and >U+10FFFF. */
    for (size_t i = 0; i < n;) {
        unsigned c = (unsigned char)s[i++], cp, more, minimum;
        if (c < 0x80) { if (c < 0x20 || c == 0x7f) return 0; continue; }
        if (c >= 0xc2 && c <= 0xdf) { cp = c & 31; more = 1; minimum = 0x80; }
        else if (c >= 0xe0 && c <= 0xef) { cp = c & 15; more = 2; minimum = 0x800; }
        else if (c >= 0xf0 && c <= 0xf4) { cp = c & 7; more = 3; minimum = 0x10000; }
        else return 0;
        if (i + more > n) return 0;
        while (more--) { unsigned b = (unsigned char)s[i++]; if ((b & 0xc0) != 0x80) return 0; cp = (cp << 6) | (b & 63); }
        if (cp < minimum || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff)) return 0;
        /* Directional overrides/isolation and C1 controls are not plan text. */
        if ((cp >= 0x80 && cp <= 0x9f) || (cp >= 0x202a && cp <= 0x202e) ||
            (cp >= 0x2066 && cp <= 0x2069)) return 0;
    }
    return 1;
}
static inline int HpCopy(char *out, size_t cap, const char *in) {
    size_t n = strlen(in);
    if (!n || n >= cap || !HpUtf8(in, n)) return 0;
    memcpy(out, in, n + 1); return 1;
}
static inline int HpId(const char *s) {
    size_t n = strlen(s);
    if (!n || n >= HP_ID) return 0;
    for (size_t i = 0; i < n; i++)
        if (!((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= 'A' && s[i] <= 'Z') ||
              (s[i] >= '0' && s[i] <= '9') || s[i] == '-' || s[i] == '.' || s[i] == '_')) return 0;
    return 1;
}
static inline int HpUnsigned(const char *s, uint64_t max, uint64_t *out) {
    uint64_t v = 0;
    if (!*s || (s[0] == '0' && s[1])) return 0;
    for (; *s; s++) {
        if (*s < '0' || *s > '9' || (uint64_t)(*s - '0') > max || v > (max - (unsigned)(*s - '0')) / 10) return 0;
        v = v * 10 + (unsigned)(*s - '0');
    }
    *out = v; return 1;
}
static inline int HpPercent(const char *s, int *out) {
    if (!strcmp(s, "-1")) { *out = -1; return 1; }
    uint64_t v;
    if (!HpUnsigned(s, 100, &v)) return 0;
    *out = (int)v; return 1;
}
static inline int HpStagePercent(const char *stage) {
    const char *names[] = {"planned", "design", "implementation", "testing", "verification", "publishing", "complete"};
    const int values[] = {0, 10, 35, 70, 85, 95, 100};
    for (int i = 0; i < 7; i++) if (!strcmp(stage, names[i])) return values[i];
    return -1;
}
static inline int HpDate(const char *s) {
    if (strlen(s) != 10 || s[4] != '-' || s[7] != '-') return 0;
    for (int i = 0; i < 10; i++) if (i != 4 && i != 7 && (s[i] < '0' || s[i] > '9')) return 0;
    int y = (s[0]-'0')*1000+(s[1]-'0')*100+(s[2]-'0')*10+s[3]-'0';
    int m = (s[5]-'0')*10+s[6]-'0', d = (s[8]-'0')*10+s[9]-'0';
    static const int days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    if (y < 2020 || y > 2100 || m < 1 || m > 12) return 0;
    int leap = m == 2 && (!(y%400) || (!(y%4) && y%100));
    return d >= 1 && d <= days[m-1]+leap;
}
static inline int HpTaskIndex(const HpFeed *f, const char *id) {
    for (int i = 0; i < f->taskCount; i++) if (!strcmp(f->tasks[i].id, id)) return i;
    return -1;
}
static inline int HpReleaseIndex(const HpFeed *f, const char *id) {
    for (int i = 0; i < f->releaseCount; i++) if (!strcmp(f->releases[i].id, id)) return i;
    return -1;
}
static inline int HpFields(char *line, char **v, int cap) {
    int n = 1; v[0] = line;
    for (char *p = line; *p; p++) if (*p == '\t') {
        if (n == cap) return 0;
        *p = 0; v[n++] = p + 1;
    }
    for (int i = 0; i < n; i++) if (!*v[i] || !HpUtf8(v[i], strlen(v[i]))) return 0;
    return n;
}
/* Transport must finish with END and a record count, including a final LF.
   A partial HTTP body, extra trailing data, duplicate ID or unknown row fails. */
static inline int HpParse(const char *bytes, size_t length, const char *branch, HpFeed *f) {
    if (!bytes || !f || !branch || !length || length > HP_MAX_BYTES || bytes[length-1] != '\n' || memchr(bytes, 0, length)) return 0;
    memset(f, 0, sizeof(*f));
    size_t pos = 0; int rows = 0, requestSeen = 0, ended = 0;
    while (pos < length) {
        const char *end = memchr(bytes+pos, '\n', length-pos);
        if (!end) return 0;
        size_t n = (size_t)(end - (bytes+pos));
        if (n && bytes[pos+n-1] == '\r') n--;
        if (!n || n >= 4096 || ended) return 0;
        char line[4096], *v[12]; uint64_t value;
        memcpy(line, bytes+pos, n); line[n] = 0;
        pos = (size_t)(end-bytes)+1;
        int fields = HpFields(line, v, 12);
        if (!fields) return 0;
#define HP_C(dst,src) do { if (!HpCopy((dst), sizeof(dst), (src))) return 0; } while (0)
        if (!rows) {
            if (fields != 5 || strcmp(v[0], "HUB-PROJECT") || strcmp(v[1], "1") || strcmp(v[2], branch)) return 0;
            HP_C(f->branch, v[2]);
            if (!HpUnsigned(v[3], 0xffffffffu, &f->revision) || !f->revision ||
                !HpUnsigned(v[4], 4102444800ULL, &f->published) || f->published < 1577836800ULL) return 0;
        } else if (!strcmp(v[0], "REQUEST")) {
            if (fields != 10 || requestSeen++ || !HpId(v[1])) return 0;
            HpRequest *r = &f->request;
            HP_C(r->id,v[1]); HP_C(r->title,v[2]); HP_C(r->stage,v[3]); HP_C(r->state,v[4]);
            if (!HpOneOf(r->state,"active|waiting|blocked|complete") || !HpPercent(v[5], &r->percent) ||
                r->percent != HpStagePercent(r->stage) || r->percent < 0 ||
                (!strcmp(r->state,"complete") != !strcmp(r->stage,"complete")) ||
                !HpUnsigned(v[6],f->published,&r->updated) || r->updated < 1577836800ULL) return 0;
            HP_C(r->last,v[7]); HP_C(r->next,v[8]);
            if (strcmp(v[9], "checkpoint")) return 0;
        } else if (!strcmp(v[0], "STEP")) {
            if (fields != 3 || f->stepCount >= HP_MAX_STEPS || !HpOneOf(v[2],"queued|active|done|blocked")) return 0;
            HpStep *s = &f->steps[f->stepCount++]; HP_C(s->label,v[1]); HP_C(s->state,v[2]);
        } else if (!strcmp(v[0], "TASK")) {
            if (fields != 11 || f->taskCount >= HP_MAX_TASKS || !HpId(v[1]) || HpTaskIndex(f,v[1]) >= 0 || !strncmp(v[1],"local-",6) ||
                !HpOneOf(v[3],"active|queued|verification|owner-good|done|paused|parked|deferred|blocked")) return 0;
            HpTask *t = &f->tasks[f->taskCount++];
            HP_C(t->id,v[1]); HP_C(t->category,v[2]); HP_C(t->state,v[3]); HP_C(t->stage,v[4]);
            t->categoryOrder=f->taskCount-1;
            for (int i=0;i<f->taskCount-1;i++) if (!strcmp(f->tasks[i].category,t->category)) { t->categoryOrder=f->tasks[i].categoryOrder; break; }
            if (!HpPercent(v[5],&t->percent) || !HpUnsigned(v[6],100000,&value)) return 0;
            t->order = (int)value; HP_C(t->title,v[7]); HP_C(t->last,v[8]); HP_C(t->next,v[9]);
            if (strcmp(v[10],"published") || (!strcmp(t->state,"done") && t->percent != 100)) return 0;
        } else if (!strcmp(v[0], "RELEASE")) {
            if (fields != 7 || f->releaseCount >= HP_MAX_RELEASES || !HpId(v[1]) || HpReleaseIndex(f,v[1]) >= 0 ||
                !HpDate(v[2]) || !HpOneOf(v[5],"released|planned|source-only") || strcmp(v[6],"curated")) return 0;
            HpRelease *r = &f->releases[f->releaseCount++];
            HP_C(r->id,v[1]); HP_C(r->date,v[2]); HP_C(r->version,v[3]); HP_C(r->title,v[4]); HP_C(r->state,v[5]);
        } else if (!strcmp(v[0], "CHANGE")) {
            if (fields != 5 || f->changeCount >= HP_MAX_CHANGES || HpReleaseIndex(f,v[1]) < 0 ||
                !HpOneOf(v[3],"added|changed|fixed")) return 0;
            HpChange *c = &f->changes[f->changeCount++];
            HP_C(c->release,v[1]); HP_C(c->app,v[2]); HP_C(c->kind,v[3]); HP_C(c->text,v[4]);
        } else if (!strcmp(v[0], "END")) {
            if (fields != 2 || !HpUnsigned(v[1],10000,&value) || value != (uint64_t)rows) return 0;
            ended = 1;
        } else return 0;
        rows++;
#undef HP_C
    }
    return ended && requestSeen == 1 && f->stepCount && f->taskCount && f->releaseCount && f->changeCount;
}
static inline int HpCanAccept(const HpFeed *old, const HpFeed *next, const char *branch, uint64_t now) {
    if (!next || strcmp(next->branch,branch) || (next->published > now && next->published-now > 300)) return 0;
    if (!old || strcmp(old->branch,branch)) return 1;
    if (next->revision < old->revision || next->published < old->published) return 0;
    if (next->revision == old->revision && memcmp(old,next,sizeof(*old))) return 0;
    if (!strcmp(next->request.id,old->request.id) && next->request.updated < old->request.updated) return 0;
    return 1;
}
static inline int HpCheckpointOld(const HpFeed *f, uint64_t now) {
    return f && strcmp(f->request.state,"complete") && now > f->request.updated && now - f->request.updated > 1800;
}
static inline int HpContains(const char *text, const char *query) {
    /* ASCII case-fold; UTF-8 non-ASCII text still matches exact byte sequences. */
    if (!*query) return 1;
    for (; *text; text++) {
        size_t i=0;
        while (query[i] && text[i]) {
            unsigned a=(unsigned char)text[i], b=(unsigned char)query[i];
            if (a>='A' && a<='Z') a+=32;
            if (b>='A' && b<='Z') b+=32;
            if (a!=b) break;
            i++;
        }
        if (!query[i]) return 1;
    }
    return 0;
}
static inline int HpTaskMatches(const HpTask *t, const char *query, const char *category, int filter) {
    if (*category && strcmp(t->category,category)) return 0;
    if (filter == 0 && HpOneOf(t->state,"done|owner-good")) return 0;
    if (filter == 2 && strcmp(t->state,"active")) return 0;
    if (filter == 3 && strcmp(t->state,"verification")) return 0;
    if (filter == 4 && !HpOneOf(t->state,"done|owner-good")) return 0;
    if (filter == 5 && !HpOneOf(t->state,"paused|parked|deferred|blocked")) return 0;
    if (filter == 6) return 0; /* local drafts only */
    return HpContains(t->id,query) || HpContains(t->title,query) || HpContains(t->category,query) ||
           HpContains(t->state,query) || HpContains(t->stage,query);
}
static inline HpPreference *HpPref(HpLocal *p, const char *id, int create, int rank) {
    for (int i=0;i<p->count;i++) if (!strcmp(p->items[i].id,id)) return &p->items[i];
    if (!create || p->count >= HP_MAX_TASKS+HP_MAX_DRAFTS || !HpId(id)) return NULL;
    HpPreference *v=&p->items[p->count++]; memset(v,0,sizeof(*v));
    memcpy(v->id,id,strlen(id)+1); v->rank=rank; return v;
}
/* Local priority is global across categories, within an explicit pin section. */
static inline int HpPinned(const HpTask *t, HpLocal *p) {
    HpPreference *v=HpPref(p,t->id,0,0); return v ? v->pinned:0;
}
static inline int HpCompare(const HpTask *a, const HpTask *b, HpLocal *p) {
    HpPreference *ap=HpPref(p,a->id,0,0), *bp=HpPref(p,b->id,0,0);
    int pinA=ap ? ap->pinned:0, pinB=bp ? bp->pinned:0;
    if (pinA!=pinB) return pinB-pinA;
    int ar=ap ? ap->rank:a->order, br=bp ? bp->rank:b->order;
    if (ar!=br) return ar<br ? -1:1;
    return strcmp(a->id,b->id);
}
/* Insert, never swap: nonmoved items (including filtered-out items) keep their
   relative order. Work on a copy so full/stale preference tables are atomic. */
static inline int HpMove(HpLocal *p, const HpTask *const *tasks, int count,
                         const char *source, const char *anchor, int after) {
    if (!p || !tasks || !source || !anchor || count<2 || count>HP_MAX_TASKS+HP_MAX_DRAFTS ||
        p->count<0 || p->count>HP_MAX_TASKS+HP_MAX_DRAFTS || (after!=0 && after!=1) || !strcmp(source,anchor)) return 0;
    const HpTask *ordered[HP_MAX_TASKS+HP_MAX_DRAFTS];
    for (int i=0;i<count;i++) {
        if (!tasks[i] || !HpId(tasks[i]->id)) return 0;
        for (int j=0;j<i;j++) if (!strcmp(tasks[i]->id,tasks[j]->id)) return 0;
        ordered[i]=tasks[i];
    }
    for (int i=0;i<count;i++) for (int j=i+1;j<count;j++)
        if (HpCompare(ordered[i],ordered[j],p)>0) { const HpTask *t=ordered[i]; ordered[i]=ordered[j]; ordered[j]=t; }
    int from=-1,to=-1;
    for (int i=0;i<count;i++) { if (!strcmp(ordered[i]->id,source)) from=i; if (!strcmp(ordered[i]->id,anchor)) to=i; }
    if (from<0 || to<0) return 0;
    int pin=HpPinned(ordered[from],p);
    if (pin!=HpPinned(ordered[to],p)) return 0;
    const HpTask *moved=ordered[from];
    memmove(ordered+from,ordered+from+1,(size_t)(count-from-1)*sizeof(ordered[0]));
    if (from<to) to--;
    to+=after;
    if (to==from) return 0; /* A real insertion is required, not a saved no-op. */
    memmove(ordered+to+1,ordered+to,(size_t)(count-to-1)*sizeof(ordered[0])); ordered[to]=moved;
    int needed=0;
    for (int i=0;i<count;i++) if (HpPinned(ordered[i],p)==pin && !HpPref(p,ordered[i]->id,0,0)) needed++;
    if (p->count+needed>HP_MAX_TASKS+HP_MAX_DRAFTS) return 0;
    HpLocal candidate=*p; int rank=0;
    for (int i=0;i<count;i++) if (HpPinned(ordered[i],p)==pin) {
        HpPreference *v=HpPref(&candidate,ordered[i]->id,1,ordered[i]->order); if (!v) return 0;
        v->rank=rank++*100;
    }
    *p=candidate; return 1;
}
/* Drafts take part in the same priority model without becoming public tasks. */
static inline int HpDraftItem(const HpLocal *p,int i,HpTask *t) {
    if (!p || !t || i<0 || i>=p->draftCount || i>=HP_MAX_DRAFTS) return 0;
    memset(t,0,sizeof(*t)); strcpy(t->id,p->drafts[i].id); strcpy(t->title,p->drafts[i].title);
    strcpy(t->category,"Local drafts"); strcpy(t->state,"queued"); strcpy(t->stage,"Local only - not sent, approved or started");
    t->percent=-1; t->categoryOrder=100000; t->order=80000+(int)(strtoul(t->id+6,NULL,10)%20000);
    strcpy(t->last,"Saved as a local draft on this PC. No remote request has been submitted.");
    strcpy(t->next,"Use Copy request, review the text and paste it into Arena. A local draft does not start a new turn.");
    return 1;
}
/* Portable geometry/context used by the real native drag interaction. */
typedef struct {
    int armed,active,dropRow,after,valid,x,y;
    uint64_t revision;
    char branch[64],source[HP_ID];
} HpDrag;
static inline void HpDragClear(HpDrag *d) { memset(d,0,sizeof(*d)); d->dropRow=-1; }
static inline int HpDragBegin(HpDrag *d,const char *branch,uint64_t revision,const char *source,int x,int y) {
    HpDrag fresh; HpDragClear(&fresh);
    if (!HpId(source) || !HpCopy(fresh.source,sizeof(fresh.source),source) || !HpCopy(fresh.branch,sizeof(fresh.branch),branch)) return 0;
    fresh.armed=1; fresh.revision=revision; fresh.x=x; fresh.y=y; *d=fresh; return 1;
}
static inline int HpDragCurrent(const HpDrag *d,const char *branch,uint64_t revision,int page,int writable) {
    return d->armed && page==1 && writable && d->revision==revision && !strcmp(d->branch,branch);
}
static inline int HpDragThreshold(int dx,int dy,int width,int height) {
    if (width<1 || height<1) return 0;
    int64_t x=dx,y=dy; if (x<0) x=-x; if (y<0) y=-y;
    return x>=width || y>=height;
}
static inline int HpDragEdge(int y,int height,int margin) {
    if (height<2 || margin<1) return 0;
    if (margin>height/2) margin=height/2;
    return y<margin ? -1:y>=height-margin ? 1:0;
}
static inline int HpDropIndex(int y,int height,int rowHeight,int top,int count,int *after) {
    *after=0;
    if (height<1 || rowHeight<1 || count<1 || count>HP_MAX_TASKS+HP_MAX_DRAFTS || top<0 || top>=count) return -1;
    int clipped=y<0 ? 0:y>=height ? height-1:y;
    int64_t index=(int64_t)top+clipped/rowHeight;
    if (index>=count) { *after=1; return count-1; }
    *after=y>=height || (y>=0 && (int64_t)(clipped%rowHeight)*2>=rowHeight);
    return (int)index;
}
static inline int HpAddDraft(HpLocal *p, const char *title) {
    if (p->draftCount >= HP_MAX_DRAFTS || strlen(title)>=HP_TITLE || !*title || !HpUtf8(title,strlen(title)) || p->nextDraft>=0xffffffffu) return 0;
    HpDraft d; memset(&d,0,sizeof(d));
    uint64_t serial=p->nextDraft+1;
    snprintf(d.id,sizeof(d.id),"local-%lu",(unsigned long)serial);
    for (int i=0;i<p->draftCount;i++) if (!strcmp(p->drafts[i].id,d.id)) return 0;
    memcpy(d.title,title,strlen(title)+1); p->drafts[p->draftCount++]=d; p->nextDraft=serial; return 1;
}
static inline int HpRemoveDraft(HpLocal *p, const char *id) {
    for (int i=0;i<p->draftCount;i++) if (!strcmp(p->drafts[i].id,id)) {
        memmove(p->drafts+i,p->drafts+i+1,(size_t)(p->draftCount-i-1)*sizeof(p->drafts[0])); p->draftCount--;
        for (int j=0;j<p->count;j++) if (!strcmp(p->items[j].id,id)) {
            memmove(p->items+j,p->items+j+1,(size_t)(p->count-j-1)*sizeof(p->items[0])); p->count--; break;
        }
        return 1;
    }
    return 0; /* canonical items can never be removed here */
}

/* Local overlay is separate, branch-scoped and never a public queue mutation. */
static inline int HpLocalParse(const char *bytes, size_t length, const char *branch, HpLocal *out) {
    if (!length || length > HP_MAX_BYTES || bytes[length-1]!='\n' || memchr(bytes,0,length)) return 0;
    HpLocal p; memset(&p,0,sizeof(p)); size_t at=0; int rows=0, ended=0;
    while (at<length) {
        const char *end=memchr(bytes+at,'\n',length-at); if (!end || ended) return 0;
        size_t n=(size_t)(end-(bytes+at)); if (n && bytes[at+n-1]=='\r') n--;
        if (!n || n>=1024) return 0;
        char line[1024], *v[6]; uint64_t value;
        memcpy(line,bytes+at,n); line[n]=0; at=(size_t)(end-bytes)+1;
        int fields=HpFields(line,v,6); if (!fields) return 0;
        if (!rows) {
            if (fields!=4 || strcmp(v[0],"HUB-LOCAL") || strcmp(v[1],"1") || strcmp(v[2],branch) ||
                !HpCopy(p.branch,sizeof(p.branch),branch) || !HpUnsigned(v[3],0xffffffffu,&p.nextDraft)) return 0;
        } else if (!strcmp(v[0],"PREF")) {
            if (fields!=4 || !HpId(v[1]) || HpPref(&p,v[1],0,0) || !HpUnsigned(v[2],100000,&value) ||
                (strcmp(v[3],"0") && strcmp(v[3],"1"))) return 0;
            HpPreference *pref=HpPref(&p,v[1],1,(int)value); if (!pref) return 0;
            pref->pinned=v[3][0]=='1';
        } else if (!strcmp(v[0],"DRAFT")) {
            if (fields!=3 || p.draftCount>=HP_MAX_DRAFTS || strncmp(v[1],"local-",6) ||
                !HpUnsigned(v[1]+6,p.nextDraft,&value) || !value) return 0;
            for (int i=0;i<p.draftCount;i++) if (!strcmp(p.drafts[i].id,v[1])) return 0;
            HpDraft *d=&p.drafts[p.draftCount++];
            if (!HpCopy(d->id,sizeof(d->id),v[1]) || !HpCopy(d->title,sizeof(d->title),v[2])) return 0;
        } else if (!strcmp(v[0],"END")) {
            if (fields!=2 || !HpUnsigned(v[1],10000,&value) || value!=(uint64_t)rows) return 0;
            ended=1;
        } else return 0;
        rows++;
    }
    if (!ended) return 0;
    *out=p; return 1;
}
static inline size_t HpLocalFormat(const HpLocal *p, char *out, size_t cap) {
    if (!cap || p->count<0 || p->count>HP_MAX_TASKS+HP_MAX_DRAFTS || p->draftCount<0 || p->draftCount>HP_MAX_DRAFTS) return 0;
    size_t used=0; int n, rows=1;
#define HP_APPEND(...) do { n=snprintf(out+used,cap-used,__VA_ARGS__); if (n<0 || (size_t)n>=cap-used) return 0; used+=(size_t)n; } while (0)
    HP_APPEND("HUB-LOCAL\t1\t%s\t%llu\n",p->branch,(unsigned long long)p->nextDraft);
    for (int i=0;i<p->count;i++) { const HpPreference *v=&p->items[i]; HP_APPEND("PREF\t%s\t%d\t%d\n",v->id,v->rank,v->pinned); rows++; }
    for (int i=0;i<p->draftCount;i++) { const HpDraft *v=&p->drafts[i]; HP_APPEND("DRAFT\t%s\t%s\n",v->id,v->title); rows++; }
    HP_APPEND("END\t%d\n",rows);
#undef HP_APPEND
    /* Fail closed on malformed caller state, too. */
    HpLocal verified; if (!HpLocalParse(out,used,p->branch,&verified)) return 0;
    return used;
}
#endif
