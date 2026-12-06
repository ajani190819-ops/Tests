/* Fault/restart/interleaving replay of the actual native Notes functions.
   Win32 and HTTP are synthetic; no Windows acceptance claim is made. */
#include "agent_notes_test_platform.h"
#include "notes_protocol_subject.h"
#include "notes_network_subject.h"
#include "notes_storage_subject.h"
#include "notes_http_subject.h"
#include "notes_delivery_subject.h"
#include "notes_worker_subject.h"
#include "notes_composer_subject.h"
#include "notes_singleton_subject.h"

static void init(void) {
    InitPaths();CHECK(g_storageReady);LoadConfig();HistLoad();
    CHECK(!g_histN&&!g_waitSound);wcscpy(editor,L"A note");g_noteHint=0;
}
static void safeHandles(void){CHECK(openFiles==0&&searches==0&&httpOpen==0);}
static void readBytes(const wchar_t *path,const void *expected,DWORD length) {
    int i=fileIndex(path);CHECK(i>=0&&files[i].size==length&&files[i].durable);
    CHECK(!length||!memcmp(files[i].bytes,expected,length));
}
static void notePath(wchar_t *path,const wchar_t *name){CHECK(NotesPath(path,512,g_outboxDir,name));}
static void queue(const wchar_t *text,wchar_t *name) {
    CHECK(OutboxAdd(text,name,80));wchar_t snip[80];HistSnip(text,snip,80);
    CHECK(HistAdd(name,L"11-16 20:31",snip));
}
static StatusPollResult flush(void) {
    StatusPollResult result;memset(&result,0,sizeof(result));
    wcscpy(result.link,g_link);wcscpy(result.outboxDir,g_outboxDir);wcscpy(result.receiptDir,g_receiptDir);
    result.startedAt=tick;result.retryNotBefore=g_retryNotBefore;
    phaseWorker=1;FlushOutbox(&result);phaseWorker=0;safeHandles();
    g_retryNotBefore=result.retryNotBefore;
    return result;
}
static void runWorker(FakeHandle *h) {
    CHECK(h&&h->kind==3&&!h->exited&&!h->closed);phaseWorker=1;h->entry(h->parameter);phaseWorker=0;
    safeHandles();
}
static void finishWorker(void) {
    FakeHandle *h=threadHandle;runWorker(h);h->exited=1;CollectStatusPoll();
}
static void finishAll(void) {
    unsigned limit=0;while(g_networkThread){CHECK(++limit<40);finishWorker();}
}
static void resetTransport(void) {
    failOpen=failTimeouts=failConnect=failRequest=0;
    failSend=failReceive=failQuery=failRead=failRedirect=forcedPostCode=appendNulTail=0;
    forcedDiscoveryCode=forcedHealthCode=forcedStatusCode=0;
    failHttpPath[0]=0;transportError=12029;
    readFailAfter=-1;postReplyOverride[0]=0;requestAdvance=0;
    setFault(F_NONE,NULL,0);
}

static void queue_failures(void) {
    init();
    const enum Fault stages[]={F_CREATE,F_WRITE,F_SHORT_WRITE,F_FLUSH,F_CLOSE,F_MOVE};
    for(unsigned i=0;i<sizeof(stages)/sizeof(*stages);i++){
        unsigned beforePosts=posts;int beforeHistory=g_histN;
        wcscpy(editor,L"cafe \u00e9, rain \u96e8, smile \U0001f642\r\nKeep this edit.");
        wchar_t original[256];wcscpy(original,editor);
        setFault(stages[i],g_outboxDir,1);QueueComposerNote();
        CHECK(!wcscmp(editor,original)&&!g_noteHint&&g_histN==beforeHistory);
        CHECK(OutboxCount()==0&&posts==beforePosts&&!g_networkThread);
        CHECK(wcsstr(g_status,L"Your text is still here"));safeHandles();
        setFault(F_NONE,NULL,0);QueueComposerNote();
        CHECK(!editor[0]&&!g_noteHint&&editorColor==COL_TXT&&OutboxCount()==1);
        wcscpy(editor,L"Next draft while delivery is in progress.");
        finishAll();CHECK(!wcscmp(editor,L"Next draft while delivery is in progress."));
        CHECK(OutboxCount()==0&&posts==beforePosts+1&&!g_sending);
    }
    wcscpy(editor,L"Allocation failure keeps this.");failAllocation=1;QueueComposerNote();failAllocation=0;
    CHECK(!wcscmp(editor,L"Allocation failure keeps this.")&&!g_networkThread);
    wcscpy(editor,L" \t\r\n\u00a0\u3000");QueueComposerNote();
    CHECK(editor[0]&&!OutboxCount()&&!g_networkThread);
    wchar_t name[80];CHECK(!OutboxAdd(editor,name,80));safeHandles();
}

static void composer_history_failure(void) {
    init();wcscpy(editor,L"A history error does not erase a safely queued note.");
    setFault(F_FLUSH,g_histPath,1);QueueComposerNote();
    CHECK(!editor[0]&&!g_noteHint&&OutboxCount()==1&&g_networkThread);
    CHECK(wcsstr(g_status,L"Recent activity could not be saved"));
    setFault(F_NONE,NULL,0);wcscpy(editor,L"Continue typing.");finishAll();
    CHECK(posts==1&&OutboxCount()==0&&!wcscmp(editor,L"Continue typing."));
    CHECK(g_histN==1&&g_hist[0].receipt[0]);safeHandles();
}

static void history_atomic(void) {
    init();wchar_t name[80];queue(L"UTF-8: \u00e9 \u96e8 \U0001f642",name);
    int index=fileIndex(g_histPath);CHECK(index>=0);
    DWORD length=files[index].size;unsigned char bytes[2048];CHECK(length<sizeof(bytes));memcpy(bytes,files[index].bytes,length);
    const enum Fault stages[]={F_CREATE,F_WRITE,F_SHORT_WRITE,F_FLUSH,F_CLOSE,F_MOVE};
    for(unsigned i=0;i<sizeof(stages)/sizeof(*stages);i++){
        wcscpy(g_hist[0].snip,L"Should not replace the last good history.");
        setFault(stages[i],g_histPath,1);CHECK(!HistSave());
        readBytes(g_histPath,bytes,length);setFault(F_NONE,NULL,0);
        HistLoad();CHECK(g_histN==1&&!wcscmp(g_hist[0].snip,L"UTF-8: \u00e9 \u96e8 \U0001f642"));safeHandles();
    }
    char legacy[512];snprintf(legacy,sizeof(legacy),"n-legacy-00000001.txt\t11-16 20:30\tlegacy UTF-8 \xc3\xa9\r\n");
    addFile(g_histPath,legacy,(DWORD)strlen(legacy),0,1);HistLoad();
    CHECK(g_histN==1&&!g_hist[0].receipt[0]&&!g_hist[0].read&&!wcscmp(g_hist[0].snip,L"legacy UTF-8 \u00e9"));
    wchar_t input[100],snip[80];for(int i=0;i<78;i++)input[i]=L'a';input[78]=0xd800;input[79]=0xdc00;input[80]=0;
    HistSnip(input,snip,80);CHECK(wcslen(snip)==78);safeHandles();
}

static void rollover(void) {
    init();wchar_t names[64][80];
    for(int i=0;i<64;i++)queue(L"A queued note beyond the short history.",names[i]);
    CHECK(g_histN==HIST_MAX&&OutboxCount()==64);
    /* A failed/missing view must not own deletion permission. */
    CHECK(DeleteFileW(g_histPath));g_histN=0;
    int rounds=0;
    while(OutboxCount()){
        CHECK(++rounds<=9);StatusPollResult result=flush();
        CHECK(result.sent>0&&result.sent<=NOTES_BATCH_MAX&&!result.localFailed&&!result.networkFailed);
    }
    CHECK(remoteCount==64&&posts==64&&g_histN==0);
    for(int i=0;i<64;i++){
        wchar_t receipt[80],proof[512];CHECK(NotesReceiptLoad(g_receiptDir,names[i],receipt));
        CHECK(NotesPath(proof,512,g_receiptDir,names[i]));int n=fileIndex(proof);CHECK(n>=0&&files[n].durable);
    }
    safeHandles();
}

static void receipt_failures(void) {
    init();const enum Fault stages[]={F_CREATE,F_WRITE,F_SHORT_WRITE,F_FLUSH,F_CLOSE,F_MOVE};
    for(unsigned i=0;i<sizeof(stages)/sizeof(*stages);i++){
        wchar_t name[80],path[512],receipt[80];queue(L"Keep the immutable owner until receipt publication.",name);notePath(path,name);
        unsigned before=posts;setFault(stages[i],g_receiptDir,1);StatusPollResult result=flush();
        CHECK(posts==before+1&&result.sent==0&&result.localFailed==1&&FileExistsW(path));
        CHECK(!NotesReceiptLoad(g_receiptDir,name,receipt));
        readBytes(path,"Keep the immutable owner until receipt publication.",(DWORD)strlen("Keep the immutable owner until receipt publication."));
        setFault(F_NONE,NULL,0);result=flush();
        CHECK(result.sent==1&&!FileExistsW(path)&&posts==before+1&&NotesReceiptLoad(g_receiptDir,name,receipt));
        HistRefreshSaved();CHECK(g_hist[0].receipt[0]&&!g_hist[0].read);
    }
    safeHandles();
}

static void cleanup_restart(void) {
    init();wchar_t name[80],path[512],proof[512],receipt[80];queue(L"Saved before interrupted local cleanup.",name);notePath(path,name);
    setFault(F_DELETE,path,1);StatusPollResult result=flush();
    CHECK(result.sent==0&&result.localFailed==1&&FileExistsW(path)&&posts==1);
    CHECK(NotesReceiptLoad(g_receiptDir,name,receipt));CHECK(NotesPath(proof,512,g_receiptDir,name));
    int i=fileIndex(proof);CHECK(i>=0&&files[i].durable);
    /* Model restart with no recent history and a different/absent receiver. */
    g_histN=0;g_link[0]=0;setFault(F_NONE,NULL,0);result=flush();
    CHECK(result.sent==1&&!FileExistsW(path)&&posts==1&&postCalls==1);
    readBytes(proof,remoteNotes[0].receipt,(DWORD)strlen(remoteNotes[0].receipt));safeHandles();
}

static void legacy_migration(void) {
    init();wchar_t name[80],path[512],receipt[80];queue(L"Old history receipt remains a valid saved proof.",name);notePath(path,name);
    wcscpy(g_hist[0].receipt,L"r_0123456789abcdef");CHECK(HistSave());
    HistLoad();HistRefreshSaved();CHECK(NotesReceiptLoad(g_receiptDir,name,receipt));
    CHECK(!wcscmp(receipt,L"r_0123456789abcdef"));g_link[0]=0;
    StatusPollResult result=flush();CHECK(result.sent==1&&!FileExistsW(path)&&!postCalls);safeHandles();
}

static void file_boundaries(void) {
    init();char bytes[64001];memset(bytes,'x',sizeof(bytes));wchar_t path[512];
    notePath(path,L"n-full-limit-00001.txt");addFile(path,bytes,64000,0,1);
    StatusPollResult result=flush();CHECK(result.sent==1&&remoteCount==1&&remoteNotes[0].length==64000&&!memcmp(remoteNotes[0].body,bytes,64000));
    /* Invalid older files remain byte-for-byte; none may become a truncated
       successful send, and they cannot starve a later valid queue item. */
    notePath(path,L"n-too-large-00001.txt");addFile(path,bytes,64001,0,1);
    wchar_t largePath[512];wcscpy(largePath,path);
    notePath(path,L"n-empty-file-0001.txt");addFile(path,NULL,0,0,1);
    const unsigned char bad[]={0xc0,0xaf};notePath(path,L"n-invalid-utf8-01.txt");addFile(path,bad,sizeof(bad),0,1);
    const char nul[]={'a',0,'b'};notePath(path,L"n-embedded-nul-01.txt");addFile(path,nul,sizeof(nul),0,1);
    notePath(path,L"n-spaces-only-001.txt");addFile(path," \t\r\n",4,0,1);
    notePath(path,L"bad+key-000000001.txt");addFile(path,"unusual name",12,0,1);
    notePath(path,L"n-directory-0001.txt");addFile(path,NULL,0,1,1);
    wchar_t name[80];queue(L"A valid item after damaged files.",name);
    result=flush();CHECK(result.sent==1&&result.localFailed==6&&remoteCount==2&&OutboxCount()==6);
    readBytes(largePath,bytes,64001);safeHandles();
}

static void partial_local_reads(void) {
    init();wchar_t name[80],path[512];queue(L"No partial local payload is allowed.",name);notePath(path,name);
    const enum Fault stages[]={F_READ,F_SHORT_READ};
    for(unsigned i=0;i<2;i++){
        setFault(stages[i],g_outboxDir,1);StatusPollResult result=flush();
        CHECK(result.localFailed==1&&!result.sent&&FileExistsW(path)&&!postCalls);
    }
    setFault(F_NONE,NULL,0);StatusPollResult result=flush();CHECK(result.sent==1&&posts==1);safeHandles();
}

static void network_failures(void) {
    init();wchar_t name[80],path[512];queue(L"Receiver retry must keep the same stable key.",name);notePath(path,name);
    for(int stage=0;stage<10;stage++){
        resetTransport();
        if(stage==0)failSend=1;
        if(stage==1)failReceive=1;
        if(stage==2)failQuery=1;
        if(stage==3)readFailAfter=7;
        if(stage==4)strcpy(postReplyOverride,"<html>{\"state\":\"saved\",\"receipt_id\":\"r_0123456789abcdef\"}</html>");
        if(stage==5){memset(postReplyOverride,'x',300);postReplyOverride[300]=0;}
        if(stage==6)strcpy(postReplyOverride,"{\"receipt_id\":\"r_0123456789abcdef\",\"state\":\"read\"}");
        if(stage==7)failRedirect=1;
        if(stage==8){char reply[128];snprintf(reply,sizeof(reply),"{\"receipt_id\":\"%s\",\"state\":\"saved\"}",remoteNotes[0].receipt);readFailAfter=(int)strlen(reply);}
        if(stage==9)appendNulTail=1;
        StatusPollResult result=flush();CHECK(!result.sent&&result.networkFailed==1&&FileExistsW(path));
        CHECK(posts<=1);safeHandles();
    }
    resetTransport();StatusPollResult result=flush();CHECK(result.sent==1&&posts==1&&!FileExistsW(path));
    CHECK(remoteNotes[0].length==strlen("Receiver retry must keep the same stable key."));safeHandles();
}

static void backoff(void) {
    init();wchar_t names[12][80];for(int i=0;i<12;i++)queue(L"Queued behind receiver rate limit.",names[i]);
    forcedPostCode=503;StatusPollResult result=flush();
    CHECK(result.sent==0&&result.networkFailed==1&&postCalls==1&&OutboxCount()==12&&!g_retryNotBefore);
    forcedPostCode=429;result=flush();
    CHECK(result.sent==0&&result.networkFailed==1&&postCalls==2&&OutboxCount()==12);
    CHECK(g_retryNotBefore==tick+60000);
    forcedPostCode=0;result=flush();CHECK(!result.sent&&!result.networkFailed&&postCalls==2&&OutboxCount()==12);
    tick+=60000;result=flush();CHECK(result.sent==NOTES_BATCH_MAX&&OutboxCount()==12-NOTES_BATCH_MAX);
    result=flush();CHECK(result.sent==12-NOTES_BATCH_MAX&&OutboxCount()==0&&posts==12);safeHandles();
}

static void snapshots(void) {
    init();wcscpy(editor,L"First owner note.");QueueComposerNote();CHECK(threadStarts==1&&g_networkJob&&g_sending);
    StatusPollResult *owned=g_networkJob;FakeHandle *h=threadHandle;
    wcscpy(editor,L"Second note during the first worker.");QueueComposerNote();
    CHECK(threadStarts==1&&g_networkJob==owned&&g_flushRequested);
    wcscpy(editor,L"Third edit must not be touched by completion.");
    g_waitSound=1;SaveConfig();unsigned beforeConfig=configWrites;
    HistEnt history[HIST_MAX];memcpy(history,g_hist,sizeof(history));
    wchar_t beforeLink[256],beforeStatus[256];wcscpy(beforeLink,g_link);wcscpy(beforeStatus,g_status);
    runWorker(h);
    CHECK(g_networkJob==owned&&g_networkThread==h&&g_sending);
    CHECK(!wcscmp(g_link,beforeLink)&&!wcscmp(g_status,beforeStatus)&&!memcmp(history,g_hist,sizeof(history)));
    CHECK(configWrites==beforeConfig&&notifications==1);
    CollectStatusPoll();CHECK(g_networkJob==owned&&g_networkThread==h&&threadStarts==1);
    h->exited=1;CollectStatusPoll();
    CHECK(!wcscmp(g_link,L"https://live.e2b.app")&&configuredSound==1&&posts==2);
    CHECK(!wcscmp(editor,L"Third edit must not be touched by completion."));
    CHECK(g_hist[0].receipt[0]&&g_hist[1].receipt[0]&&!g_hist[0].read&&!g_hist[1].read);
    finishAll();CHECK(!g_sending&&!g_networkJob&&threadStarts==2);safeHandles();
}

static void late_followup(void) {
    init();wcscpy(editor,L"The first immutable submission.");QueueComposerNote();
    FakeHandle *first=threadHandle;StatusPollResult *snapshot=g_networkJob;runWorker(first);
    CHECK(snapshot->left==0&&posts==1&&g_networkThread==first);
    wcscpy(editor,L"A new submission after the old scan completed.");QueueComposerNote();
    CHECK(g_flushRequested&&threadStarts==1&&OutboxCount()==1);
    wcscpy(editor,L"Keep the latest unsent edit.");
    first->exited=1;CollectStatusPoll();CHECK(g_networkThread&&threadStarts==2);
    finishAll();CHECK(posts==2&&OutboxCount()==0&&!g_sending);
    CHECK(!wcscmp(editor,L"Keep the latest unsent edit."));safeHandles();
}

static void read_receipts(void) {
    init();wchar_t name[80];for(int i=0;i<6;i++)queue(L"Only the actual checkpoint may mark this Read.",name);
    StartStatusPoll();finishAll();CHECK(remoteCount==6);
    tick+=600000;StartStatusPoll();finishAll();
    for(int i=0;i<g_histN;i++)CHECK(!g_hist[i].read&&g_hist[i].receipt[0]);
    for(int i=0;i<remoteCount;i++)remoteNotes[i].read=1;
    StartStatusPoll();FakeHandle *h=threadHandle;runWorker(h);h->exited=1;
    unsigned polled=receiptCalls;setFault(F_MOVE,g_histPath,1);CollectStatusPoll();
    CHECK(wcsstr(g_status,L"could not be saved locally"));
    for(int i=0;i<g_histN;i++)CHECK(!g_hist[i].read);
    setFault(F_NONE,NULL,0);
    for(int pass=0;pass<4;pass++){tick+=15000;StartStatusPoll();finishAll();}
    CHECK(receiptCalls>polled);
    for(int i=0;i<g_histN;i++)CHECK(g_hist[i].read);
    memset(g_hist,0,sizeof(g_hist));g_histN=0;HistLoad();
    CHECK(g_histN==6);for(int i=0;i<g_histN;i++)CHECK(g_hist[i].read);safeHandles();
}

static void waiting(void) {
    init();strcpy(statusReply,"{\"waiting\":true,\"wait_id\":\"w_0123456789abcdef\"}");
    StartStatusPoll();runWorker(threadHandle);CHECK(!shownAlerts&&!g_activeWait[0]);
    threadHandle->exited=1;CollectStatusPoll();CHECK(shownAlerts==1&&!wcscmp(g_activeWait,L"w_0123456789abcdef")&&!g_waitSound);
    CHECK(!wcscmp(lastRelay,g_activeWait)&&!wcscmp(configuredWait,g_activeWait));
    StartStatusPoll();finishAll();CHECK(shownAlerts==1);
    strcpy(statusReply,"{\"waiting\":true,\"wait_id\":\"w_1123456789abcdef\"}");
    StartStatusPoll();finishAll();CHECK(shownAlerts==2);
    failSend=1;StartStatusPoll();finishAll();CHECK(!g_activeWait[0]&&!lastRelay[0]&&!g_sessionOnline);
    resetTransport();StartStatusPoll();finishAll();CHECK(shownAlerts==2&&g_activeWait[0]);
    strcpy(statusReply,"{\"waiting\":true,\"wait_id\":\"short\"}");
    StartStatusPoll();finishAll();CHECK(!g_activeWait[0]&&shownAlerts==2);safeHandles();
}

static void discovery(void) {
    init();selectedBranch[0]=0;
    StartStatusPoll();finishAll();CHECK(!discoveryCalls&&!g_discoveryAt&&statusCalls==1&&g_sessionOnline&&!wcscmp(g_link,L"https://old.e2b.app"));
    wcscpy(selectedBranch,L"arena/first-tests");strcpy(healthReply,"<html>not the API</html>");
    StartStatusPoll();finishAll();CHECK(discoveryCalls==1&&healthCalls==1&&!wcscmp(g_link,L"https://old.e2b.app"));
    strcpy(healthReply,"ok");StartStatusPoll();finishAll();CHECK(discoveryCalls==1);
    tick+=60000;StartStatusPoll();finishAll();CHECK(discoveryCalls==2&&!wcscmp(g_link,L"https://live.e2b.app"));
    strcpy(discoveryReply,"https://next.e2b.app/\r\n");wcscpy(selectedBranch,L"arena/second-tests");
    StartStatusPoll();finishAll();CHECK(discoveryCalls==3&&!wcscmp(g_link,L"https://next.e2b.app"));
    tick+=60000;strcpy(discoveryReply,"https://evil.example/path?extra=1");
    StartStatusPoll();finishAll();CHECK(discoveryCalls==4&&!wcscmp(g_link,L"https://next.e2b.app"));safeHandles();
}

static void transport_details(void) {
    init();int *faults[]={&failOpen,&failTimeouts,&failConnect,&failRequest,&failSend,&failReceive,&failQuery,&failRead,&failRedirect};
    for(unsigned i=0;i<sizeof(faults)/sizeof(*faults);i++){
        resetTransport();*faults[i]=1;StatusPollResult job;memset(&job,0,sizeof(job));job.startedAt=tick;
        char output[128]="must be cleared";
        if(i<8){
            phaseWorker=1;int got=HttpGetText(L"https://live.e2b.app/status",output,sizeof(output),&job,NOTES_STAGE_STATUS);phaseWorker=0;
            CHECK(!got&&!output[0]&&job.requestIssue.stage==NOTES_STAGE_STATUS);
            CHECK(job.requestIssue.kind==NOTES_ISSUE_WINDOWS&&job.requestIssue.code==12029);safeHandles();
        }
        phaseWorker=1;int posted=HttpPostNote(L"https://live.e2b.app",L"/note",L"n-transport-synthetic-0001","synthetic",9,output,sizeof(output),&job);phaseWorker=0;
        CHECK(!posted&&!output[0]&&job.requestIssue.stage==NOTES_STAGE_POST);
        CHECK(job.requestIssue.kind==NOTES_ISSUE_WINDOWS&&job.requestIssue.code==12029);safeHandles();
    }
    resetTransport();StatusPollResult job;memset(&job,0,sizeof(job));job.startedAt=tick;char output[128];
    forcedStatusCode=403;phaseWorker=1;CHECK(!HttpGetText(L"https://live.e2b.app/status",output,sizeof(output),&job,NOTES_STAGE_STATUS));phaseWorker=0;
    CHECK(job.requestIssue.kind==NOTES_ISSUE_HTTP&&job.requestIssue.code==403&&!output[0]);safeHandles();
    resetTransport();phaseWorker=1;CHECK(HttpGetText(L"https://live.e2b.app/status",output,sizeof(output),&job,NOTES_STAGE_STATUS)>0);phaseWorker=0;
    CHECK(!job.requestIssue.kind&&!job.requestIssue.code&&strstr(output,"waiting"));safeHandles();
}

static void discovery_details(void) {
    init();g_link[0]=selectedBranch[0]=0;wchar_t names[14][80];
    for(int i=0;i<14;i++)queue(L"Synthetic note retained across discovery failures.",names[i]);
    wcscpy(editor,L"Keep the next unsent draft intact.");
    StartStatusPoll();finishAll();
    CHECK(OutboxCount()==14&&!posts&&!getCalls&&!g_discoveryAt&&!g_sessionOnline);
    CHECK(g_discoveryIssue.kind==NOTES_ISSUE_NO_BRANCH&&wcsstr(DeliverySummary(),L"Hub"));
    wcscpy(selectedBranch,L"arena/first-tests");forcedDiscoveryCode=404;StartStatusPoll();finishAll();
    CHECK(OutboxCount()==14&&discoveryCalls==1&&g_discoveryIssue.stage==NOTES_STAGE_DISCOVERY);
    CHECK(g_discoveryIssue.kind==NOTES_ISSUE_HTTP&&g_discoveryIssue.code==404&&wcsstr(DeliverySummary(),L"HTTP 404"));
    StartStatusPoll();finishAll();CHECK(discoveryCalls==1&&wcsstr(DeliverySummary(),L"HTTP 404"));
    forcedDiscoveryCode=0;forcedHealthCode=503;wcscpy(selectedBranch,L"arena/second-tests");StartStatusPoll();finishAll();
    CHECK(discoveryCalls==2&&!g_link[0]&&OutboxCount()==14);
    CHECK(g_discoveryIssue.stage==NOTES_STAGE_HEALTH&&g_discoveryIssue.code==503&&wcsstr(DeliverySummary(),L"HTTP 503"));
    resetTransport();failSend=1;wcscpy(failHttpPath,L"/health");transportError=12175;tick+=60000;
    StartStatusPoll();finishAll();CHECK(!g_link[0]&&OutboxCount()==14&&!posts);
    CHECK(g_discoveryIssue.kind==NOTES_ISSUE_WINDOWS&&g_discoveryIssue.code==12175);
    CHECK(wcsstr(DeliverySummary(),L"TLS verification failed")&&wcsstr(DeliverySummary(),L"12175"));
    resetTransport();strcpy(discoveryReply,"https://bad.example/path?private=do-not-display");tick+=60000;StartStatusPoll();finishAll();
    CHECK(g_discoveryIssue.kind==NOTES_ISSUE_ADDRESS&&OutboxCount()==14&&!posts);
    CHECK(!wcsstr(DeliverySummary(),L"bad.example")&&!wcsstr(DeliverySummary(),L"private"));
    for(int i=0;i<14;i++){
        wchar_t path[512];notePath(path,names[i]);
        readBytes(path,"Synthetic note retained across discovery failures.",(DWORD)strlen("Synthetic note retained across discovery failures."));
        CHECK(!g_hist[i].receipt[0]&&!g_hist[i].read);
    }
    strcpy(discoveryReply,"https://live.e2b.app\n");tick+=60000;StartStatusPoll();finishAll();
    CHECK(posts==14&&!OutboxCount()&&g_sessionOnline&&!g_connectionDetail[0]&&!g_discoveryIssue.kind);
    CHECK(!wcscmp(editor,L"Keep the next unsent draft intact."));
    for(int i=0;i<14;i++)CHECK(g_hist[i].receipt[0]&&!g_hist[i].read);safeHandles();
}

static void connection_details(void) {
    init();QueueComposerNote();finishAll();CHECK(g_lastOk==1&&g_sessionOnline&&!g_connectionDetail[0]);
    failSend=1;wcscpy(failHttpPath,L"/status");transportError=12007;tick+=15000;StartStatusPoll();finishAll();
    CHECK(g_lastOk==1&&!g_sessionOnline&&wcsstr(g_connectionDetail,L"Receiver status"));
    CHECK(wcsstr(DeliverySummary(),L"name lookup failed")&&wcsstr(DeliverySummary(),L"12007"));
    CHECK(DeliverySummary()==g_connectionDetail&&!wcsstr(DeliverySummary(),L"persistence is confirmed"));
    resetTransport();strcpy(statusReply,"<html>private response not for UI</html>");StartStatusPoll();finishAll();
    CHECK(!g_sessionOnline&&wcsstr(DeliverySummary(),L"invalid or incomplete reply"));
    CHECK(!wcsstr(DeliverySummary(),L"private response")&&!shownAlerts);
    forcedStatusCode=401;StartStatusPoll();finishAll();CHECK(wcsstr(DeliverySummary(),L"HTTP 401"));
    resetTransport();strcpy(statusReply,"{\"waiting\":false,\"wait_id\":\"\"}");StartStatusPoll();finishAll();
    CHECK(g_sessionOnline&&!g_connectionDetail[0]&&wcsstr(DeliverySummary(),L"Receiver is reachable"));
    CHECK(g_hist[0].receipt[0]&&!g_hist[0].read);safeHandles();
}

static void delivery_details(void) {
    init();QueueComposerNote();finishAll();CHECK(posts==1&&!OutboxCount());
    wchar_t name[80],path[512];queue(L"Unsent synthetic note after a Saved item.",name);notePath(path,name);
    strcpy(statusReply,"{\"waiting\":true,\"wait_id\":\"w_0123456789abcdef\"}");
    forcedPostCode=503;unsigned reads=receiptCalls;StartStatusPoll();finishAll();
    CHECK(g_sessionOnline&&g_activeWait[0]&&OutboxCount()==1&&posts==1&&receiptCalls>reads);
    CHECK(DeliverySummary()==g_connectionDetail&&wcsstr(DeliverySummary(),L"Note delivery: HTTP 503"));
    forcedPostCode=429;StartStatusPoll();finishAll();CHECK(wcsstr(DeliverySummary(),L"HTTP 429"));
    unsigned attempted=postCalls;StartStatusPoll();finishAll();
    CHECK(postCalls==attempted&&OutboxCount()==1&&wcsstr(DeliverySummary(),L"HTTP 429"));
    readBytes(path,"Unsent synthetic note after a Saved item.",(DWORD)strlen("Unsent synthetic note after a Saved item."));
    resetTransport();tick+=60000;StartStatusPoll();finishAll();
    CHECK(posts==2&&!OutboxCount()&&!g_connectionDetail[0]&&g_sessionOnline);
    for(int i=0;i<g_histN;i++)CHECK(g_hist[i].receipt[0]&&!g_hist[i].read);safeHandles();
}

static void detail_bounds(void) {
    init();wchar_t branch[64];wcscpy(selectedBranch,L"arena/correct-tests");NotesReadHubBranch(branch,64);
    CHECK(!wcscmp(branch,selectedBranch));wcscpy(selectedBranch,L"arena/invalid?query");NotesReadHubBranch(branch,64);CHECK(!branch[0]);
    for(unsigned stage=NOTES_STAGE_BRANCH;stage<=NOTES_STAGE_RECEIPT;stage++)for(unsigned kind=NOTES_ISSUE_NONE;kind<=NOTES_ISSUE_NO_BRANCH;kind++){
        NotesConnectionIssue issue={stage,kind,4294967295u};
        struct {wchar_t before,text[9],after;} out;out.before=0x1234;out.after=0x5678;for(int i=0;i<9;i++)out.text[i]=L'x';
        NotesIssueText(&issue,out.text,9);CHECK(out.before==0x1234&&out.after==0x5678);
        CHECK(out.text[8]==0||(!kind&&!out.text[0]));
    }
    wchar_t unchanged[8]=L"keep";NotesConnectionIssue issue={NOTES_STAGE_STATUS,NOTES_ISSUE_HTTP,403};
    NotesIssueText(&issue,unchanged,1);CHECK(!wcscmp(unchanged,L"keep"));NotesIssueText(&issue,NULL,9);
    NotesIssueText(NULL,unchanged,8);CHECK(!unchanged[0]);safeHandles();
}

static void cancellation(void) {
    init();wchar_t name[80];queue(L"An exit or expired job must not lose this.",name);
    StartStatusPoll();FakeHandle *h=threadHandle;CHECK(g_networkJob);
    SetEvent(g_networkStop);g_quitting=1;runWorker(h);
    CHECK(!postCalls&&!getCalls&&OutboxCount()==1&&g_networkThread==h);
    CollectStatusPoll();CHECK(g_networkThread==h);h->exited=1;CollectStatusPoll();
    CHECK(!g_networkThread&&!g_networkJob&&!shownAlerts);
    StartStatusPoll();CHECK(threadStarts==1);
    StatusPollResult expired;memset(&expired,0,sizeof(expired));wcscpy(expired.link,g_link);
    wcscpy(expired.outboxDir,g_outboxDir);wcscpy(expired.receiptDir,g_receiptDir);
    tick+=NOTES_WORK_BUDGET_MS;expired.startedAt=tick-NOTES_WORK_BUDGET_MS;
    phaseWorker=1;FlushOutbox(&expired);phaseWorker=0;
    CHECK(!postCalls&&OutboxCount()==1);safeHandles();
}

static void start_failures(void) {
    init();failThread=1;QueueComposerNote();
    CHECK(!editor[0]&&OutboxCount()==1&&!g_networkThread&&!g_networkJob&&!g_sending&&g_flushRequested);
    wcscpy(editor,L"A next draft after the failed thread start.");failThread=0;StartStatusPoll();finishAll();
    CHECK(OutboxCount()==0&&posts==1&&!wcscmp(editor,L"A next draft after the failed thread start."));
    wchar_t name[80];queue(L"The job allocation must not own my queue.",name);
    failAllocation=1;StartStatusPoll();failAllocation=0;
    CHECK(!g_networkThread&&!g_networkJob&&!g_sending&&OutboxCount()==1);
    StartStatusPoll();finishAll();CHECK(posts==2&&OutboxCount()==0);safeHandles();
}

static void local_storage(void) {
    localAppData[0]=0;InitPaths();CHECK(!g_storageReady&&!creates);
    wcscpy(editor,L"Cannot be silently cleared without local storage.");QueueComposerNote();
    CHECK(editor[0]&&!g_networkThread&&!g_histN&&!postCalls);
    for(int i=0;i<299;i++)localAppData[i]=L'x';localAppData[299]=0;InitPaths();CHECK(!g_storageReady);
    wcscpy(localAppData,L"C:\\Users\\Synthetic\\AppData\\Local");
    wchar_t path[512];CHECK(NotesPath(path,512,localAppData,L"AgentNotes"));addFile(path,"not a directory",15,0,1);
    InitPaths();CHECK(!g_storageReady);StartStatusPoll();CHECK(!g_networkThread);safeHandles();
}

static void collisions(void) {
    init();wchar_t path[512],name[80]=L"unchanged";
    notePath(path,L"n-00003039-000003e8-00000001-72727272.txt");addFile(path,"the original owner",18,0,1);
    CHECK(!OutboxAdd(L"must not overwrite",name,80));CHECK(!wcscmp(name,L"unchanged"));
    readBytes(path,"the original owner",18);CHECK(OutboxCount()==1);
    notePath(path,L"n-00003039-000003e8-00000002-72727272.txt.tmp");
    addFile(path,"a staged interrupted owner",26,0,1);
    CHECK(!OutboxAdd(L"must not replace a staged record",name,80));
    readBytes(path,"a staged interrupted owner",26);CHECK(OutboxCount()==1);
    CHECK(OutboxAdd(L"the next unique key",name,80));CHECK(OutboxCount()==2);safeHandles();
}

static void corrupt_proof(void) {
    init();wchar_t name[80],path[512],proof[512];queue(L"Both original and corrupt proof are preserved.",name);notePath(path,name);
    CHECK(NotesPath(proof,512,g_receiptDir,name));addFile(proof,"not a receipt",13,0,1);
    wcscpy(g_hist[0].receipt,L"r_0123456789abcdef");HistRefreshSaved();
    readBytes(proof,"not a receipt",13);
    StatusPollResult result=flush();CHECK(result.localFailed==1&&!postCalls&&FileExistsW(path));
    readBytes(proof,"not a receipt",13);safeHandles();
}

static void singleton(void) {
    if(!strcmp(scenario,"singleton-new")){
        CHECK(NotesClaimInstance()&&g_instanceMutex&&g_showEvent&&!dialogs);
    }else if(!strcmp(scenario,"singleton-lock-failure")){
        failMutex=1;CHECK(!NotesClaimInstance()&&dialogs==1&&!g_showEvent);
    }else if(!strcmp(scenario,"singleton-event-failure")){
        failEvent=1;CHECK(!NotesClaimInstance()&&dialogs==1&&g_instanceMutex);
    }else{
        mutexExists=1;
        if(!strcmp(scenario,"singleton-hung"))otherResponds=0;
        if(!strcmp(scenario,"singleton-starting"))hasOtherWindow=0;
        CHECK(!NotesClaimInstance()&&!g_instanceMutex&&!g_showEvent);
        CHECK(windowNudges==(unsigned)hasOtherWindow&&foregroundGrants==(unsigned)hasOtherWindow);
        CHECK(dialogs==(unsigned)(hasOtherWindow&&!otherResponds));
    }
    CHECK(!writes&&!postCalls&&!threadStarts);safeHandles();
}

static void fallback(void) {
    init();wcscpy(editor,L"This draft is not uploaded to Google by opening a link.");
    OpenNotesFallback();CHECK(wcsstr(g_status,L"Docs Saved is not Read"));
    browserFails=1;OpenNotesFallback();CHECK(wcsstr(g_status,L"Could not open"));
    CHECK(!wcscmp(editor,L"This draft is not uploaded to Google by opening a link.")&&!postCalls&&!OutboxCount()&&!threadStarts);safeHandles();
}


static void hosted_key(void) {
    init();LoadDeviceKey();CHECK(NotesDeviceKeyValid(g_deviceKey));
    wchar_t original[80],path[512];wcscpy(original,g_deviceKey);CHECK(NotesPath(path,512,g_cfgDir,L"connection.key"));
    int i=fileIndex(path);CHECK(i>=0&&files[i].size==66&&files[i].durable);
    g_deviceKey[0]=0;LoadDeviceKey();CHECK(!wcscmp(original,g_deviceKey));
    CHECK(DeleteFileW(path));setFault(F_FLUSH,path,1);LoadDeviceKey();CHECK(!g_deviceKey[0]&&!FileExistsW(path));
    setFault(F_NONE,NULL,0);LoadDeviceKey();CHECK(NotesDeviceKeyValid(g_deviceKey));
    addFile(path,"corrupt capability",18,0,1);LoadDeviceKey();CHECK(!g_deviceKey[0]);readBytes(path,"corrupt capability",18);
    safeHandles();
}
static void hosted_security(void) {
    init();LoadDeviceKey();CHECK(NotesHostedBase(NOTES_HOSTED_BASE)&&NotesOriginValid(NOTES_HOSTED_BASE));
    CHECK(!NotesHostedBase(L"https://ckwxwjorkqlrkiwmfkcp.supabase.co/functions/v1/agent-notes.evil"));
    CHECK(!NotesOriginValid(L"http://ckwxwjorkqlrkiwmfkcp.supabase.co/functions/v1/agent-notes"));
    CHECK(!NotesOriginValid(L"https://evil.invalid/functions/v1/agent-notes"));
    wchar_t url[384];_snwprintf(url,384,L"%ls/status",NOTES_HOSTED_BASE);
    CHECK(NotesHostedCredentialUrl(url));
    char code[16];CHECK(NotesPairReply("{\"paired\":false,\"pair_code\":\"ABCD1234EF56\"}",code,16)==0&&!strcmp(code,"ABCD1234EF56"));
    CHECK(NotesPairReply("{\"paired\":true,\"pair_code\":\"\"}",code,16)==1);
    const char *bad[]={"{\"paired\":true}","{\"paired\":false,\"pair_code\":\"bad\"}","{\"paired\":true,\"pair_code\":\"ABCD1234EF56\"}","{\"paired\":\"true\",\"pair_code\":\"\"}"};
    for(unsigned i=0;i<sizeof(bad)/sizeof(*bad);i++)CHECK(NotesPairReply(bad[i],code,16)<0);
    StatusPollResult job;memset(&job,0,sizeof(job));wcscpy(job.deviceKey,g_deviceKey);job.startedAt=tick;char body[256];
    phaseWorker=1;CHECK(HttpGetText(url,body,sizeof(body),&job,NOTES_STAGE_STATUS)>0);phaseWorker=0;
    CHECK(deviceHeaders==1&&redirectBlocks==1&&!wcscmp(lastDeviceHeader,g_deviceKey));
    _snwprintf(url,384,L"%ls/health",NOTES_HOSTED_BASE);CHECK(!NotesHostedCredentialUrl(url));
    phaseWorker=1;CHECK(HttpGetText(url,body,sizeof(body),&job,NOTES_STAGE_HEALTH)>0);phaseWorker=0;CHECK(deviceHeaders==1);
    phaseWorker=1;HttpGetText(L"https://raw.githubusercontent.com/any/status",body,sizeof(body),&job,NOTES_STAGE_DISCOVERY);phaseWorker=0;CHECK(deviceHeaders==1);
    phaseWorker=1;HttpGetText(L"https://old.e2b.app/status",body,sizeof(body),&job,NOTES_STAGE_STATUS);phaseWorker=0;CHECK(deviceHeaders==1);
    _snwprintf(url,384,L"%ls/status",NOTES_HOSTED_BASE);failRedirect=1;
    unsigned before=getCalls;phaseWorker=1;CHECK(!HttpGetText(url,body,sizeof(body),&job,NOTES_STAGE_STATUS));phaseWorker=0;
    CHECK(getCalls==before&&job.requestIssue.kind==NOTES_ISSUE_WINDOWS);resetTransport();
    job.paired=0;char receipt[80];phaseWorker=1;
    CHECK(!HttpPostNote(NOTES_HOSTED_BASE,L"/note",L"n_hosted_security", "retained",8,receipt,80,&job));phaseWorker=0;
    CHECK(!postCalls);safeHandles();
}
static void hosted_flow(void) {
    init();LoadDeviceKey();wchar_t names[16][80];for(int i=0;i<16;i++)queue(L"Synthetic pending hosted note.",names[i]);
    strcpy(discoveryReply,"https://ckwxwjorkqlrkiwmfkcp.supabase.co/functions/v1/agent-notes\n");
    strcpy(statusReply,"{\"waiting\":false,\"wait_id\":\"\",\"paired\":false,\"pair_code\":\"ABCD1234EF56\"}");
    wcscpy(editor,L"Keep editing while pairing.");StartStatusPoll();finishAll();
    CHECK(!wcscmp(g_link,NOTES_HOSTED_BASE)&&OutboxCount()==16&&!postCalls);
    CHECK(wcsstr(g_status,L"ABCD1234EF56")&&wcsstr(g_connectionDetail,L"approval"));
    CHECK(!wcscmp(editor,L"Keep editing while pairing."));
    strcpy(statusReply,"{\"waiting\":false,\"wait_id\":\"\",\"paired\":true,\"pair_code\":\"\"}");
    StartStatusPoll();finishAll();CHECK(!OutboxCount()&&posts==16&&remoteCount==16);
    CHECK(deviceHeaders>=18&&redirectBlocks>=18&&wcsstr(lastRequestPath,L"/functions/v1/agent-notes/"));
    for(int i=0;i<16;i++){wchar_t id[80];CHECK(NotesReceiptLoad(g_receiptDir,names[i],id)&&!g_hist[i].read);}
    CHECK(!wcscmp(editor,L"Keep editing while pairing."));safeHandles();
}

int main(int argc,char **argv) {
    CHECK(argc==2);scenario=argv[1];
    if(!strcmp(scenario,"queue-failures"))queue_failures();
    else if(!strcmp(scenario,"composer-history-failure"))composer_history_failure();
    else if(!strcmp(scenario,"history-atomic"))history_atomic();
    else if(!strcmp(scenario,"rollover"))rollover();
    else if(!strcmp(scenario,"receipt-failures"))receipt_failures();
    else if(!strcmp(scenario,"cleanup-restart"))cleanup_restart();
    else if(!strcmp(scenario,"legacy-migration"))legacy_migration();
    else if(!strcmp(scenario,"file-boundaries"))file_boundaries();
    else if(!strcmp(scenario,"partial-local-reads"))partial_local_reads();
    else if(!strcmp(scenario,"network-failures"))network_failures();
    else if(!strcmp(scenario,"backoff"))backoff();
    else if(!strcmp(scenario,"snapshots"))snapshots();
    else if(!strcmp(scenario,"late-followup"))late_followup();
    else if(!strcmp(scenario,"read-receipts"))read_receipts();
    else if(!strcmp(scenario,"waiting"))waiting();
    else if(!strcmp(scenario,"discovery"))discovery();
    else if(!strcmp(scenario,"transport-details"))transport_details();
    else if(!strcmp(scenario,"discovery-details"))discovery_details();
    else if(!strcmp(scenario,"connection-details"))connection_details();
    else if(!strcmp(scenario,"delivery-details"))delivery_details();
    else if(!strcmp(scenario,"detail-bounds"))detail_bounds();
    else if(!strcmp(scenario,"cancellation"))cancellation();
    else if(!strcmp(scenario,"start-failures"))start_failures();
    else if(!strcmp(scenario,"local-storage"))local_storage();
    else if(!strcmp(scenario,"collisions"))collisions();
    else if(!strcmp(scenario,"corrupt-proof"))corrupt_proof();
    else if(!strcmp(scenario,"fallback"))fallback();
    else if(!strcmp(scenario,"hosted-key"))hosted_key();
    else if(!strcmp(scenario,"hosted-security"))hosted_security();
    else if(!strcmp(scenario,"hosted-flow"))hosted_flow();
    else if(!strncmp(scenario,"singleton-",10))singleton();
    else CHECK(0);
    for(int i=0;i<FILES;i++)free(files[i].bytes);
    for(int i=0;i<remoteCount;i++)free(remoteNotes[i].body);
    printf("Notes reliability %s passed\n",scenario);return 0;
}
