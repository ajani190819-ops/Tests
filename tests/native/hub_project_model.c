/* Production portable model ABI for Python property/regression tests. */
#include "../../project-hub/src/parts/project_model.h"
#ifdef _WIN32
#define EXPORT __declspec(dllexport)
#else
#define EXPORT __attribute__((visibility("default")))
#endif
EXPORT HpFeed *hp_feed(void) { return (HpFeed *)calloc(1,sizeof(HpFeed)); }
EXPORT HpLocal *hp_local(const char *branch) { HpLocal *p=(HpLocal *)calloc(1,sizeof(HpLocal)); if (p) HpCopy(p->branch,sizeof(p->branch),branch); return p; }
EXPORT void hp_free(void *p) { free(p); }
EXPORT int hp_parse(HpFeed *f,const char *s,size_t n,const char *branch) { return HpParse(s,n,branch,f); }
EXPORT int hp_accept(HpFeed *a,HpFeed *b,const char *branch,uint64_t now) { return HpCanAccept(a,b,branch,now); }
EXPORT int hp_old(HpFeed *f,uint64_t now) { return HpCheckpointOld(f,now); }
EXPORT int hp_value(HpFeed *f,int key) {
    if (key==0) return f->request.percent;
    if (key==1) return f->taskCount;
    if (key==2) return f->releaseCount;
    if (key==3) return f->changeCount;
    if (key==4) return f->stepCount;
    return (int)f->revision;
}
EXPORT const char *hp_text(HpFeed *f,int key,int i) {
    if (key==0) return f->request.title;
    if (key==1) return f->tasks[i].id;
    if (key==2) return f->tasks[i].state;
    if (key==3) return f->tasks[i].last;
    return f->request.id;
}
EXPORT int hp_utf8(const char *s,size_t n) { return HpUtf8(s,n); }
EXPORT int hp_search(HpFeed *f,int i,const char *query,const char *category,int filter) { return HpTaskMatches(&f->tasks[i],query,category,filter); }
EXPORT int hp_compare(HpFeed *f,HpLocal *p,int a,int b) { return HpCompare(&f->tasks[a],&f->tasks[b],p); }
static int HpFixtureTasks(HpFeed *f,HpLocal *p,const HpTask **tasks,HpTask *drafts) {
    int count=0;
    for (int i=0;i<f->taskCount;i++) tasks[count++]=&f->tasks[i];
    for (int i=0;i<p->draftCount;i++) { if (!HpDraftItem(p,i,&drafts[i])) return 0; tasks[count++]=&drafts[i]; }
    return count;
}
EXPORT int hp_move(HpFeed *f,HpLocal *p,const char *source,const char *anchor,int after) {
    const HpTask *tasks[HP_MAX_TASKS+HP_MAX_DRAFTS]; HpTask drafts[HP_MAX_DRAFTS];
    int count=HpFixtureTasks(f,p,tasks,drafts); return HpMove(p,tasks,count,source,anchor,after);
}
EXPORT int hp_bad_move(HpFeed *f,HpLocal *p,int fault) {
    const HpTask *tasks[HP_MAX_TASKS+HP_MAX_DRAFTS]; HpTask drafts[HP_MAX_DRAFTS];
    int count=HpFixtureTasks(f,p,tasks,drafts); HpTask invalid=f->tasks[0];
    const char *source=f->tasks[0].id,*anchor=f->tasks[1].id;
    if (fault==0) tasks[0]=NULL;
    if (fault==1) tasks[2]=tasks[0];
    if (fault==2) count=HP_MAX_TASKS+HP_MAX_DRAFTS+1;
    if (fault==3) count=1;
    if (fault==4) return HpMove(p,tasks,count,source,anchor,2);
    if (fault==5) source="missing-stable-id";
    if (fault==6) return HpMove(p,NULL,count,source,anchor,1);
    if (fault==7) return HpMove(NULL,tasks,count,source,anchor,1);
    if (fault==8) count=-1;
    if (fault==9) { strcpy(invalid.id,"invalid/id"); tasks[0]=&invalid; }
    if (fault==10) return HpMove(p,tasks,count,NULL,anchor,1);
    if (fault==11) return HpMove(p,tasks,count,source,NULL,1);
    return HpMove(p,tasks,count,source,anchor,1);
}
EXPORT size_t hp_order(HpFeed *f,HpLocal *p,char *out,size_t cap) {
    const HpTask *tasks[HP_MAX_TASKS+HP_MAX_DRAFTS]; HpTask drafts[HP_MAX_DRAFTS];
    int count=HpFixtureTasks(f,p,tasks,drafts);
    for (int i=0;i<count;i++) for (int j=i+1;j<count;j++) if (HpCompare(tasks[i],tasks[j],p)>0) {
        const HpTask *t=tasks[i]; tasks[i]=tasks[j]; tasks[j]=t;
    }
    size_t used=0;
    for (int i=0;i<count;i++) { int n=snprintf(out+used,cap-used,"%s\n",tasks[i]->id); if (n<0 || (size_t)n>=cap-used) return 0; used+=(size_t)n; }
    return used;
}
EXPORT HpDrag *hp_drag(void) { HpDrag *d=(HpDrag *)calloc(1,sizeof(*d)); if (d) HpDragClear(d); return d; }
EXPORT int hp_drag_begin(HpDrag *d,const char *branch,uint64_t revision,const char *source,int x,int y) { return HpDragBegin(d,branch,revision,source,x,y); }
EXPORT int hp_drag_current(HpDrag *d,const char *branch,uint64_t revision,int page,int writable) { return HpDragCurrent(d,branch,revision,page,writable); }
EXPORT void hp_drag_clear(HpDrag *d) { HpDragClear(d); }
EXPORT int hp_drag_value(HpDrag *d,int key) { return key==0 ? d->armed:key==1 ? d->dropRow:key==2 ? d->x:d->y; }
EXPORT int hp_drag_threshold(int dx,int dy,int w,int h) { return HpDragThreshold(dx,dy,w,h); }
EXPORT int hp_drag_edge(int y,int h,int margin) { return HpDragEdge(y,h,margin); }
EXPORT int hp_drop_index(int y,int h,int rowHeight,int top,int count,int *after) { return HpDropIndex(y,h,rowHeight,top,count,after); }
EXPORT int hp_pin(HpFeed *f,HpLocal *p,int i) { HpPreference *v=HpPref(p,f->tasks[i].id,1,f->tasks[i].order); if (!v) return 0; v->pinned=!v->pinned; return 1; }
EXPORT int hp_draft(HpLocal *p,const char *title) { return HpAddDraft(p,title); }
EXPORT int hp_remove(HpLocal *p,const char *id) { return HpRemoveDraft(p,id); }
EXPORT const char *hp_draft_text(HpLocal *p,int i,int key) { return key ? p->drafts[i].title:p->drafts[i].id; }
EXPORT int hp_local_count(HpLocal *p,int key) { return key ? p->count:p->draftCount; }
EXPORT size_t hp_format(HpLocal *p,char *out,size_t cap) { return HpLocalFormat(p,out,cap); }
EXPORT int hp_local_parse(HpLocal *p,const char *s,size_t n,const char *branch) { return HpLocalParse(s,n,branch,p); }
#ifdef HP_MODEL_MAIN
int main(int argc,char **argv) {
    if (argc!=2) return 2;
    FILE *file=fopen(argv[1],"rb"); if (!file) return 3;
    char *bytes=(char *)malloc(HP_MAX_BYTES+1); if (!bytes) return 4;
    size_t n=fread(bytes,1,HP_MAX_BYTES+1,file); fclose(file);
    if (!n || n>HP_MAX_BYTES) return 5;
    char branch[64]; const char *tab=memchr(bytes,'\t',n); if (!tab) return 6;
    tab=memchr(tab+1,'\t',n-(size_t)(tab+1-bytes)); if (!tab) return 7;
    const char *end=memchr(tab+1,'\t',n-(size_t)(tab+1-bytes)); if (!end || (size_t)(end-tab-1)>=sizeof(branch)) return 8;
    memcpy(branch,tab+1,(size_t)(end-tab-1)); branch[end-tab-1]=0;
    HpFeed *f=hp_feed(); if (!f || !HpParse(bytes,n,branch,f)) return 9;
    for (size_t cut=0;cut<n;cut++) if (HpParse(bytes,cut,branch,f)) return 10;
    if (!HpParse(bytes,n,branch,f)) return 11;
    uint32_t random=42;
    for (int i=0;i<12000;i++) {
        random=random*1664525u+1013904223u; size_t at=random%n; char before=bytes[at];
        random=random*1664525u+1013904223u; bytes[at]=(char)(random>>24);
        (void)HpParse(bytes,n,branch,f); bytes[at]=before;
    }
    HpLocal *p=hp_local(branch); if (!p) return 12;
    for (int i=0;i<HP_MAX_DRAFTS;i++) if (!HpAddDraft(p,"Local UTF-8 draft \xc3\xa9")) return 13;
    char local[65536]; size_t count=HpLocalFormat(p,local,sizeof(local)); if (!count) return 14;
    for (size_t cut=0;cut<count;cut++) if (HpLocalParse(local,cut,branch,p)) return 15;
    if (!HpLocalParse(local,count,branch,p)) return 16;
    /* Maximum live table plus repeated insertion/invalid-input replay under
       sanitizers. Functional ordering has an independent Python list oracle. */
    if (!HpParse(bytes,n,branch,f)) return 17;
    for (int i=f->taskCount;i<HP_MAX_TASKS;i++) {
        HpTask *t=&f->tasks[i]; memset(t,0,sizeof(*t)); snprintf(t->id,sizeof(t->id),"capacity-%d",i);
        strcpy(t->category,"Capacity"); t->order=3000+i*100;
    }
    f->taskCount=HP_MAX_TASKS;
    for (int i=0;i<HP_MAX_TASKS;i+=7) if (!hp_pin(f,p,i)) return 18;
    for (int i=0;i<80;i++) {
        const HpTask *tasks[HP_MAX_TASKS+HP_MAX_DRAFTS]; HpTask drafts[HP_MAX_DRAFTS];
        int total=HpFixtureTasks(f,p,tasks,drafts);
        random=random*1664525u+1013904223u; int from=(int)(random%(unsigned)total);
        random=random*1664525u+1013904223u; int to=(int)(random%(unsigned)total);
        HpLocal prior=*p; int moved=HpMove(p,tasks,total,tasks[from]->id,tasks[to]->id,i%2);
        if (!moved && memcmp(&prior,p,sizeof(prior))) return 19;
        count=HpLocalFormat(p,local,sizeof(local)); if (!count || !HpLocalParse(local,count,branch,p)) return 20;
    }
    for (int i=0;i<12;i++) { HpLocal prior=*p; if (hp_bad_move(f,p,i) || memcmp(&prior,p,sizeof(prior))) return 21; }
    int after=0; if (HpDropIndex(0,240,82,0,120,&after)!=0 || after) return 22;
    hp_free(p); hp_free(f); free(bytes);
    puts("Hub project model truncation/fuzz/local/priority replay passed"); return 0;
}
#endif
