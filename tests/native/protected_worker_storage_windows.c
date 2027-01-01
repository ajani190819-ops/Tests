/* Actual descriptor and established Windows SHA provider APIs. No protected
   install, consent, ACL changes, process launch, tasks or app/device access. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <sddl.h>
#include <stdio.h>
#include <string.h>
#include "../../shared/win32/protected_worker_storage.h"
#define CHECK(x) do { if(!(x)){fprintf(stderr,"FAIL native storage L%d: %s (Windows %lu)\n",__LINE__,#x,(unsigned long)GetLastError());return 1;} }while(0)
static int Empty(const void *v,size_t n) { const BYTE *p=v;for(size_t i=0;i<n;++i)if(p[i])return 0;return 1; }
static int Descriptor(void) {
    const wchar_t *text[]={
        L"O:BAG:BAD:P(A;;FA;;;SY)(A;;FA;;;BA)(A;;GRGX;;;BU)",
        L"O:SYG:SYD:P(A;;FA;;;SY)(A;;FA;;;BA)(A;;GRGX;;;BU)",
        L"O:BUG:BAD:P(A;;FA;;;SY)(A;;FA;;;BA)(A;;GRGX;;;BU)",
        L"O:BAG:BAD:P(A;;FA;;;SY)(A;;FA;;;BA)(A;;GA;;;BU)",
        L"O:BAG:BAD:P(A;;FA;;;SY)(A;;FA;;;BA)(A;;WD;;;BU)",
        L"O:BAG:BAD:P(A;;FA;;;SY)(A;;FA;;;BA)(A;;DC;;;BU)",
        L"O:BAG:BAD:P(A;;FA;;;SY)(A;;FA;;;BA)(D;;GW;;;BU)",
        L"O:BAG:BAD:(A;;FA;;;SY)(A;;FA;;;BA)(A;;GRGX;;;BU)",
        L"O:BAG:BAD:P(A;;FA;;;BA)(A;;GRGX;;;BU)" };
    for(unsigned i=0;i<sizeof(text)/sizeof(text[0]);++i){PSECURITY_DESCRIPTOR sd=NULL;
        CHECK(ConvertStringSecurityDescriptorToSecurityDescriptorW(text[i],SDDL_REVISION_1,&sd,NULL));
        CHECK(!!SuiteWorkerStorageDescriptorSafe(sd,FALSE)==(i<2));CHECK(!LocalFree(sd));}
    PSECURITY_DESCRIPTOR sd=NULL;
    CHECK(ConvertStringSecurityDescriptorToSecurityDescriptorW(L"O:BAG:BAD:P(A;;FA;;;SY)(A;;FA;;;BA)(A;;0x4;;;BU)",SDDL_REVISION_1,&sd,NULL));
    CHECK(!SuiteWorkerStorageDescriptorSafe(sd,FALSE)&&SuiteWorkerStorageDescriptorSafe(sd,TRUE));CHECK(!LocalFree(sd));
    CHECK(!SuiteWorkerStorageDescriptorSafe(NULL,FALSE));return 0;
}
static int Digest(void) {
    static const BYTE expected[32]={0xba,0x78,0x16,0xbf,0x8f,0x01,0xcf,0xea,0x41,0x41,0x40,0xde,0x5d,0xae,0x22,0x23,0xb0,0x03,0x61,0xa3,0x96,0x17,0x7a,0x9c,0xb4,0x10,0xff,0x61,0xf2,0x00,0x15,0xad};
    BYTE digest[32];CHECK(SuiteWorkerPayloadDigest((const BYTE *)"abc",3,digest)&&!memcmp(digest,expected,32));
    CHECK(!SuiteWorkerPayloadDigest(NULL,3,digest)&&Empty(digest,32));
    CHECK(!SuiteWorkerPayloadDigest((const BYTE *)"abc",0,digest)&&Empty(digest,32));
    CHECK(!SuiteWorkerPayloadDigest((const BYTE *)"abc",SUITE_WORKER_MAX_PAYLOAD+1,digest)&&Empty(digest,32));
    CHECK(!SuiteWorkerPayloadDigest((const BYTE *)"abc",3,NULL));return 0;
}
static int NoInstallation(void) {
    /* An isolated CI machine has no installation of THIS fixed, non-executable
       fixture payload. This is a negative read-only check, not a positive test
       of protected storage. No arbitrary temporary root can be supplied. */
    BYTE payload[4096];memset(payload,0x5c,sizeof(payload));payload[0]='M';payload[1]='Z';
    for(uint16_t feature=1;feature<=2;++feature){SuiteWorkerPinnedPayload pinned;uint32_t evidence=UINT32_MAX;memset(&pinned,0x55,sizeof(pinned));
        CHECK(!SuiteWorkerOpenPinnedPayload(feature,payload,sizeof(payload),&pinned,&evidence));
        CHECK(!evidence&&Empty(&pinned,sizeof(pinned)));CHECK(SuiteWorkerClosePinnedPayload(&pinned));}
    SuiteWorkerPinnedPayload p;uint32_t evidence=UINT32_MAX;
    CHECK(!SuiteWorkerOpenPinnedPayload(0,payload,sizeof(payload),&p,&evidence)&&!evidence&&Empty(&p,sizeof(p)));
    CHECK(!SuiteWorkerClosePinnedPayload(NULL));return 0;
}
int main(int argc,char **argv) {
    if(argc!=2)return 2;
    int result=2;
    if(!strcmp(argv[1],"descriptor-policy"))result=Descriptor();else if(!strcmp(argv[1],"provider-digest"))result=Digest();else if(!strcmp(argv[1],"uninstalled-refusal"))result=NoInstallation();
    if(!result)printf("PASS native worker storage %s\n",argv[1]);
    return result;
}
