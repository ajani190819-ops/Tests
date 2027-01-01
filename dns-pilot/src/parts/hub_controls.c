/* Hub v3 adapter: the existing Pilot UI/controller remains the sole owner.
   Ordinary Hub is read-only. Each mutation uses this exact image's short-lived
   elevated helper, after explicit UAC, without starting another Pilot/engine. */
#define SC_SERVER
#define SC_CLIENT
#include "../../../shared/win32/suite_control.h"
static ScServer g_controlServer;

static uint64_t DnsControlGeneration(void) {
    uint64_t h=ScHash(1,&g_auto,sizeof(g_auto));
    h=ScHash(h,&g_intervalMin,sizeof(g_intervalMin));
    h=ScHash(h,&g_ifIndex,sizeof(g_ifIndex));
    h=ScHash(h,&g_lastTestAt,sizeof(g_lastTestAt));
    h=ScHash(h,&g_best4,sizeof(g_best4));
    return ScHash(h,&g_best6,sizeof(g_best6));
}
static void ControlRead(ScSnapshot *s) {
    s->generation=DnsControlGeneration();
    s->value=g_auto!=0; s->value2=g_intervalMin;
    s->flags=(g_auto ? SC_ON : 0) | ((g_testing || DnsBackgroundBusy()) ? SC_BUSY : 0) |
        (InterlockedCompareExchange(&g_dnsApplyPaused,0,0) ? SC_PAUSED : 0);
    ScText(s->title,sizeof(s->title),g_adName);
    char status[1600]; ScText(status,sizeof(status),g_status);
    snprintf(s->summary,sizeof(s->summary),"Live Auto: %s. Interval: %d minutes (0 = live watch). Last known Pilot DNS, not an OS query: IPv4 %s; IPv6 %s. ",
        g_auto ? "on" : "off",g_intervalMin,g_curV4[0] ? g_curV4 : "unknown",g_curV6[0] ? g_curV6 : "unknown");
    const char *tail=strlen(status)<sizeof(s->summary)-strlen(s->summary) ? status : "Long status; view native Pilot.";
    strncat(s->summary,tail,sizeof(s->summary)-strlen(s->summary)-1);
    s->total=(uint32_t)g_rowCount;
    for (int i=0;i<g_rowCount && s->count<SC_ROWS;i++) {
        const Row *r=&g_rows[i]; ScRow *row=&s->rows[s->count++];
        row->id=i; row->kind=SC_DNS_ROW;
        row->value=r->tested && r->ok ? r->med : -1;
        row->flags=((i==g_best4 || i==g_best6) ? SC_CHOSEN : 0) | (!r->tested ? SC_PENDING : 0);
        snprintf(row->label,sizeof(row->label),"%s%s",SERVERS[r->srv].name,r->isBackup ? " (secondary)" : "");
        snprintf(row->detail,sizeof(row->detail),"IPv%d %s | %s | rank %d",r->family,r->ip,
            !r->tested ? "not tested" : r->ok ? (r->usedTcp ? "TCP" : "UDP") : "unreachable",r->rank);
    }
}
static uint32_t ControlRun(const ScRequest *q) {
    if (!g_elevated || g_quitting) return SC_DENIED;
    if (q->op==SC_PRIMARY) { SetPilotAuto(q->value); return SC_OK; }
    if (q->op==SC_SECONDARY) {
        /* The native button and Hub share cancellation, save and test intent. */
        SetPilotInterval(q->value);
        return g_intervalMin==q->value ? SC_OK : SC_FAILED;
    }
    if (q->op==SC_TEST) {
        if (g_testing || DnsBackgroundBusy()) return SC_FAILED;
        StartTest(0); return g_testing || g_testQueued ? SC_OK : SC_FAILED;
    }
    if (q->op==SC_APPLY) {
        if (g_testing || DnsBackgroundBusy() || (g_best4<0 && g_best6<0)) return SC_FAILED;
        DoApplyFastest(1); return DnsBackgroundBusy() ? SC_OK : SC_FAILED;
    }
    return SC_INVALID;
}
/* Strict whole-token decimal parsing: no command string, path, resolver or
   adapter index crosses this helper boundary. No startup/config setup runs. */
static int DnsControlHelper(void) {
    int argc=0; wchar_t **argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    uint64_t values[6]={0}; int ok=argv && argc==8 && !wcscmp(argv[1],L"--hub-control");
    for (int i=0;ok && i<6;i++) {
        if (!argv[i+2][0]) { ok=0; break; }
        for (const wchar_t *p=argv[i+2];*p;p++) {
            unsigned digit=(unsigned)(*p-L'0');
            if (digit>9 || values[i]>(UINT64_MAX-digit)/10) { ok=0; break; }
            values[i]=values[i]*10+digit;
        }
    }
    if (argv) LocalFree(argv);
    if (!ok || !IsElevated() || !values[0] || values[0]>UINT32_MAX ||
        !values[1] || !values[2] || !values[3] || values[4]>SC_APPLY || values[5]>300) return SC_INVALID;
    static ScRequest q; static ScClient client;
    q.magic=SC_MAGIC; q.version=SC_VERSION; q.bytes=sizeof(q); q.app=SC_DNS;
    q.pid=(DWORD)values[0]; q.session=values[1]; q.generation=values[2]; q.sequence=values[3];
    q.op=(uint32_t)values[4]; q.value=(int32_t)values[5]; q.row=SC_NO_ROW; q.expires=1;
    ScSnapshot check; ScSnapshotInit(&check,SC_DNS); check.pid=q.pid; check.session=q.session; check.generation=q.generation;
    if (q.op==SC_GET || ScPolicy(&q,&check,SC_PEER_ADMIN_APP)!=SC_OK) return SC_INVALID;
    wchar_t image[MAX_PATH];
    if (!ScCurrentImage(image) || !ScClientBegin(&client,&q,image)) return 10;
    uint64_t until=GetTickCount64()+SC_TIMEOUT_MS+1000;
    while (GetTickCount64()<until) {
        if (ScClientPoll(&client)) return client.result==SC_IO_OK ? (int)client.reply.status : 10;
        Sleep(10);
    }
    ScClientCancel(&client); /* static buffers survive until process teardown */
    return 10;
}
