/* Production portable ABI/policy. No network, Windows, engines or settings. */
#include "../../shared/suite_control_model.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"Hub controls model L%d: %s\n",__LINE__,#x); return 1; } } while (0)
static ScRequest q;
static ScSnapshot s;
static void reset(int app) {
    memset(&q,0,sizeof(q)); memset(&s,0,sizeof(s));
    q.magic=s.magic=SC_MAGIC; q.version=s.version=SC_VERSION;
    q.bytes=sizeof(q); s.bytes=sizeof(s); q.app=s.app=app;
    q.pid=s.pid=72; q.session=s.session=1234; q.sequence=s.sequence=500;
    s.generation=44; q.expires=2500; q.row=SC_NO_ROW;
}
static void row(int kind,int id) {
    ScRow *r=&s.rows[s.count++]; r->id=id; r->kind=kind; r->value=500; s.total=s.count;
}
static int test(const char *name) {
    if (!strcmp(name,"layout")) {
        CHECK(sizeof(q)==4168 && sizeof(s)==77384 && sizeof(ScRow)==476);
        CHECK(offsetof(ScRequest,text)==72 && offsetof(ScSnapshot,rows)==1224);
        CHECK(SC_ROWS==160 && SC_TEXT==4096 && SC_TIMEOUT_MS==2000);
    } else if (!strcmp(name,"read")) {
        for (int app=SC_DNS;app<=SC_WEATHER;app++) {
            reset(app); CHECK(ScPolicy(&q,&s,SC_PEER_HUB)==SC_OK);
            CHECK(ScPolicy(&q,&s,0)==SC_DENIED);
            q.generation=1; CHECK(ScPolicy(&q,&s,SC_PEER_HUB)==SC_INVALID); q.generation=0;
            q.value=1; CHECK(ScPolicy(&q,&s,SC_PEER_HUB)==SC_INVALID); q.value=0;
            q.row=0; CHECK(ScPolicy(&q,&s,SC_PEER_HUB)==SC_INVALID); q.row=SC_NO_ROW;
            q.text[0]='x'; CHECK(ScPolicy(&q,&s,SC_PEER_HUB)==SC_INVALID);
        }
    } else if (!strcmp(name,"identity")) {
        reset(SC_LIGHTING); CHECK(ScPolicy(NULL,&s,1)==SC_INVALID && ScPolicy(&q,NULL,1)==SC_INVALID);
        ScRequest base=q;
        for (int i=0;i<11;i++) {
            q=base;
            if (i==0) q.magic^=1;
            if (i==1) q.version++;
            if (i==2) q.bytes--;
            if (i==3) q.app++;
            if (i==4) q.pid++;
            if (i==5) q.session++;
            if (i==6) q.sequence=0;
            if (i==7) q.reserved=1;
            if (i==8) q.flags=1;
            if (i==9) memset(q.text,'x',sizeof(q.text));
            if (i==10) q.expires=0;
            CHECK(ScPolicy(&q,&s,SC_PEER_HUB)==SC_INVALID);
        }
    } else if (!strcmp(name,"deadline")) {
        reset(SC_AUDIO); CHECK(!ScTimely(NULL,500));
        CHECK(ScTimely(&q,500) && ScTimely(&q,2500));
        CHECK(!ScTimely(&q,499) && !ScTimely(&q,2501));
        q.expires=UINT64_MAX; CHECK(!ScTimely(&q,3)); CHECK(ScTimely(&q,UINT64_MAX));
    } else if (!strcmp(name,"dns-authority")) {
        reset(SC_DNS); q.generation=s.generation;
        for (uint32_t op=SC_PRIMARY;op<=SC_APPLY;op++) {
            q.op=op; q.value=0;
            CHECK(ScPolicy(&q,&s,SC_PEER_HUB)==SC_DENIED);
        }
        q.op=SC_PRIMARY; CHECK(ScPolicy(&q,&s,SC_PEER_ADMIN_APP)==SC_OK);
        q.value=1; CHECK(ScPolicy(&q,&s,SC_PEER_ADMIN_APP)==SC_OK);
        q.value=2; CHECK(ScPolicy(&q,&s,SC_PEER_ADMIN_APP)==SC_INVALID);
        q.value=0; q.op=SC_APPLY; CHECK(ScPolicy(&q,&s,SC_PEER_ADMIN_APP)==SC_OK);
        q.op=SC_TEST; CHECK(ScPolicy(&q,&s,SC_PEER_ADMIN_APP)==SC_OK);
    } else if (!strcmp(name,"dns-interval")) {
        reset(SC_DNS); q.generation=s.generation; q.op=SC_SECONDARY;
        for (int i=-1;i<=301;i++) {
            int allowed=i==0 || i==15 || i==30 || i==60 || i==120 || i==300;
            q.value=i; CHECK((ScPolicy(&q,&s,SC_PEER_ADMIN_APP)==SC_OK)==allowed);
        }
    } else if (!strcmp(name,"stale")) {
        reset(SC_AUDIO); q.op=SC_VALUE; row(SC_SESSION,1000); q.row=1000; q.value=500;
        CHECK(ScPolicy(&q,&s,SC_PEER_HUB)==SC_STALE);
        q.generation=s.generation-1; CHECK(ScPolicy(&q,&s,SC_PEER_HUB)==SC_STALE);
        q.generation=s.generation; CHECK(ScPolicy(&q,&s,SC_PEER_HUB)==SC_OK);
        q.row=1001; CHECK(ScPolicy(&q,&s,SC_PEER_HUB)==SC_STALE);
        q.row=1000; q.text[0]='x'; CHECK(ScPolicy(&q,&s,SC_PEER_HUB)==SC_INVALID);
    } else if (!strcmp(name,"lighting")) {
        reset(SC_LIGHTING); q.generation=s.generation; q.op=SC_PRIMARY;
        for (int i=-1;i<=1001;i++) { q.value=i; CHECK((ScPolicy(&q,&s,1)==SC_OK)==(i>=0 && i<=1000)); }
        row(SC_LIGHT,0); row(SC_EFFECT_ROW,103); q.row=0; q.op=SC_EFFECT; q.value=103;
        CHECK(ScPolicy(&q,&s,1)==SC_OK); q.value=0; CHECK(ScPolicy(&q,&s,1)==SC_INVALID);
        q.value=999; CHECK(ScPolicy(&q,&s,1)==SC_INVALID);
        q.op=SC_VALUE; q.value=100; CHECK(ScPolicy(&q,&s,1)==SC_OK); q.value=101; CHECK(ScPolicy(&q,&s,1)==SC_INVALID);
        q.op=SC_ENABLE; q.value=1; CHECK(ScPolicy(&q,&s,1)==SC_OK); q.value=2; CHECK(ScPolicy(&q,&s,1)==SC_INVALID);
        q.op=SC_SPEED;
        for (int i=0;i<52;i++) { q.value=i; CHECK((ScPolicy(&q,&s,1)==SC_OK)==(i>=1 && i<=50)); }
    } else if (!strcmp(name,"audio")) {
        reset(SC_AUDIO); q.generation=s.generation; row(SC_ENDPOINT,3); row(SC_SESSION,1004);
        for (int i=0;i<2;i++) {
            q.row=i ? 1004 : 3; q.op=SC_VALUE;
            for (int v=-1;v<=1001;v++) { q.value=v; CHECK((ScPolicy(&q,&s,1)==SC_OK)==(v>=0 && v<=1000)); }
            q.op=SC_MUTE;
            for (int v=-1;v<3;v++) { q.value=v; CHECK((ScPolicy(&q,&s,1)==SC_OK)==(v==0 || v==1)); }
            q.value=0; q.op=SC_SELECT; CHECK((ScPolicy(&q,&s,1)==SC_OK)==!i);
        }
        q.row=1004; q.op=SC_VALUE; s.rows[1].value=-1; CHECK(ScPolicy(&q,&s,1)==SC_INVALID);
        q.op=SC_MUTE; CHECK(ScPolicy(&q,&s,1)==SC_INVALID);
        CHECK(ScPolicy(&q,&s,SC_PEER_ADMIN_APP)==SC_DENIED);
        q.row=3; q.op=SC_SELECT; q.value=0; s.rows[0].flags=SC_PAUSED;
        CHECK(ScPolicy(&q,&s,1)==SC_INVALID);
    } else if (!strcmp(name,"weather-private")) {
        reset(SC_WEATHER); q.generation=s.generation; row(SC_PLACE,1); row(SC_FORECAST,100);
        q.op=SC_SELECT; q.row=1; CHECK(ScPolicy(&q,&s,1)==SC_OK);
        q.row=100; CHECK(ScPolicy(&q,&s,1)==SC_INVALID);
        q.row=SC_NO_ROW; q.op=SC_REFRESH; CHECK(ScPolicy(&q,&s,1)==SC_OK);
        reset(SC_NOTES); q.generation=s.generation; q.op=SC_NOTE; strcpy(q.text,"private note");
        CHECK(ScPolicy(&q,&s,1)==SC_INVALID);
        q.text[0]=0; CHECK(ScPolicy(&q,&s,1)!=SC_OK);
    } else if (!strcmp(name,"reply")) {
        reset(SC_AUDIO); row(SC_ENDPOINT,0); row(SC_SESSION,1000);
        CHECK(ScReplyValid(&s,&q));
        ScSnapshot base=s;
        for (int i=0;i<19;i++) {
            s=base;
            if (i==0) s.magic++;
            if (i==1) s.version++;
            if (i==2) s.bytes--;
            if (i==3) s.app++;
            if (i==4) s.pid++;
            if (i==5) s.session++;
            if (i==6) s.sequence++;
            if (i==7) s.generation=0;
            if (i==8) s.status=SC_UNSUPPORTED+1;
            if (i==9) s.count=SC_ROWS+1;
            if (i==10) s.total=0;
            if (i==11) s.reserved=1;
            if (i==12) s.flags=0x8000;
            if (i==13) memset(s.title,'x',sizeof(s.title));
            if (i==14) memset(s.summary,'x',sizeof(s.summary));
            if (i==15) s.rows[0].reserved=1;
            if (i==16) s.rows[0].kind=SC_FORECAST+1;
            if (i==17) s.rows[0].flags=0x8000;
            if (i==18) s.rows[1].id=s.rows[0].id;
            CHECK(!ScReplyValid(&s,&q));
        }
        s=base; s.count=s.total=SC_ROWS;
        for (uint32_t i=0;i<SC_ROWS;i++) { s.rows[i].id=(int)i; s.rows[i].kind=SC_SESSION; }
        CHECK(ScReplyValid(&s,&q));
    } else if (!strcmp(name,"utf8")) {
        const char *good[]={"", "hello", "\xc2\xa2", "\xe2\x82\xac", "\xf0\x9f\x92\xa1", "\xf4\x8f\xbf\xbf"};
        const char *bad[]={"\x80", "\xc0\xaf", "\xe0\x80\xaf", "\xed\xa0\x80", "\xf0\x80\x80\xaf", "\xf4\x90\x80\x80", "\xf5\x80\x80\x80", "\xe2\x82"};
        for (size_t i=0;i<sizeof(good)/sizeof(good[0]);i++) CHECK(ScUtf8(good[i],strlen(good[i])+1));
        for (size_t i=0;i<sizeof(bad)/sizeof(bad[0]);i++) CHECK(!ScUtf8(bad[i],strlen(bad[i])+1));
        CHECK(!ScUtf8("abc",3) && ScUtf8("abc",4));
    } else return 2;
    return 0;
}
int main(int argc,char **argv) {
    if (argc!=2) return 2;
    int result=test(argv[1]);
    if (!result) printf("PASS Hub controls model %s\n",argv[1]);
    return result;
}
