/* Actual read-only storage adapter with deterministic Windows API faults.
   SID/descriptor/hash calls are simulated; no ACL, file or crypto operation is
   performed by this portable test. The native fixture uses the real SDK/APIs. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <wchar.h>
#include <aclapi.h>
#include <sddl.h>
#include <shlobj.h>
#include <bcrypt.h>
#include "../../shared/win32/protected_worker_identity.h"
#include "../../shared/win32/protected_worker_storage.h"
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FAIL storage L%d: %s\n",__LINE__,#x);return 1; } } while(0)
#define ALG ((HANDLE)(uintptr_t)1000)
#define HASH ((HANDLE)(uintptr_t)1001)
static BYTE payload[40000];
static SID admin_sid,system_sid,installer_sid,user_sid,other_sid;
static struct { ACCESS_ALLOWED_ACE ace; DWORD tail[16]; } aces[4];
static ACL acl;
static struct { int marker; } descriptor;
static PSID owner;
static int policy, crypto, failure, open_fail, meta_fail, path_fail, reparse_at, wrong_kind, bad_links;
static int opens, closes, frees, security_reads, hash_opens, hash_creates, hash_inputs, hash_finishes, hash_destroys, alg_closes;
static int bad_api, close_fail, free_fail_n, reader_calls, match_calls, live, file_reads;
static DWORD input_size, read_offset, test_feature;
static const wchar_t *root,*sid_text;
static wchar_t paths[20][MAX_PATH];
static int is_directory[20], handle_live[20], unprotected_at, descriptor_index;
static DWORD last_share[20],last_flags[20],last_access[20];
static void Sid(SID *s,DWORD value) { memset(s,0,sizeof(*s));s->Revision=1;s->SubAuthorityCount=1;s->SubAuthority[0]=value; }
static int SameSid(PSID a,PSID b) { return a&&b&&!memcmp(a,b,sizeof(SID)); }
static void Reset(void) {
    policy=crypto=failure=open_fail=meta_fail=path_fail=reparse_at=wrong_kind=bad_links=unprotected_at=descriptor_index=0;
    opens=closes=frees=security_reads=hash_opens=hash_creates=hash_inputs=hash_finishes=hash_destroys=alg_closes=0;
    bad_api=close_fail=free_fail_n=reader_calls=match_calls=live=file_reads=0;input_size=sizeof(payload);read_offset=0;test_feature=SUITE_WORKER_GUARD;
    root=L"C:\\Program Files";sid_text=L"S-1-5-21-123";memset(paths,0,sizeof(paths));memset(handle_live,0,sizeof(handle_live));
    Sid(&admin_sid,26);Sid(&system_sid,22);Sid(&installer_sid,80);Sid(&user_sid,100);Sid(&other_sid,77);owner=&admin_sid;
    memset(&acl,0,sizeof(acl));acl.AceCount=3;memset(aces,0,sizeof(aces));
    for(unsigned i=0;i<3;++i){aces[i].ace.Header.AceSize=20;aces[i].ace.Mask=i<2?GENERIC_ALL:FILE_GENERIC_READ|FILE_GENERIC_EXECUTE;
        SID *sid=(SID *)&aces[i].ace.SidStart;*sid=i==0?admin_sid:i==1?system_sid:user_sid;}
    for(size_t i=0;i<sizeof(payload);++i)payload[i]=(BYTE)(i*13U+7U);
    payload[0]='M';payload[1]='Z';
}
BOOL IsValidSecurityDescriptor(PSECURITY_DESCRIPTOR sd) { return sd==&descriptor&&policy!=1; }
BOOL CreateWellKnownSid(WELL_KNOWN_SID_TYPE kind,PSID domain,PSID out,DWORD *bytes) { if(domain||*bytes<sizeof(SID)||policy==2)return FALSE;
    memcpy(out,kind==WinBuiltinAdministratorsSid?&admin_sid:&system_sid,sizeof(SID));*bytes=sizeof(SID);return TRUE; }
BOOL GetSecurityDescriptorOwner(PSECURITY_DESCRIPTOR sd,PSID *out,BOOL *ignored) { (void)sd;*out=policy==4?NULL:owner;*ignored=FALSE;return policy!=3; }
BOOL GetSecurityDescriptorControl(PSECURITY_DESCRIPTOR sd,SECURITY_DESCRIPTOR_CONTROL *out,DWORD *rev) { (void)sd;*out=policy==6||(unprotected_at&&unprotected_at==descriptor_index)?0:SE_DACL_PROTECTED;*rev=1;return policy!=5; }
BOOL GetSecurityDescriptorDacl(PSECURITY_DESCRIPTOR sd,BOOL *present,PACL *out,BOOL *ignored) { (void)sd;*present=policy!=8;*out=policy==9?NULL:&acl;*ignored=FALSE;return policy!=7; }
BOOL IsValidAcl(PACL a) { return a==&acl&&policy!=10; }
BOOL GetAce(PACL a,DWORD i,void **out) { if(a!=&acl||i>=4||policy==11)return FALSE;*out=policy==12?NULL:&aces[i];return TRUE; }
BOOL IsValidSid(PSID sid) { SID *s=sid;return s&&s->Revision==1&&s->SubAuthorityCount==1&&policy!=13; }
DWORD GetLengthSid(PSID sid) { (void)sid;return policy==14?16:12; }
BOOL EqualSid(PSID a,PSID b) { return SameSid(a,b); }
BOOL ConvertStringSidToSidW(const wchar_t *text,PSID *out) { if(!wcsstr(text,L"956008885")||policy==15)return FALSE;*out=&installer_sid;return TRUE; }
BOOL ConvertSidToStringSidW(PSID sid,LPWSTR *out) { if(!SameSid(sid,&user_sid)||failure==3)return FALSE;*out=(LPWSTR)sid_text;return TRUE; }
HANDLE LocalFree(HANDLE p) { ++frees;return failure==4||free_fail_n==frees?p:NULL; }
LONG BCryptOpenAlgorithmProvider(BCRYPT_ALG_HANDLE *out,const wchar_t *name,const wchar_t *provider,DWORD flags) {
    ++hash_opens;if(wcscmp(name,L"SHA256")||provider||flags)bad_api=1;*out=ALG;return crypto==1?-1:0; }
LONG BCryptCreateHash(BCRYPT_ALG_HANDLE alg,BCRYPT_HASH_HANDLE *out,PUCHAR object,DWORD size,PUCHAR secret,DWORD secret_size,DWORD flags) {
    ++hash_creates;if(alg!=ALG||object||size||secret||secret_size||flags)bad_api=1;*out=HASH;return crypto==2?-1:0; }
LONG BCryptHashData(BCRYPT_HASH_HANDLE hash,PUCHAR bytes,DWORD size,DWORD flags) { ++hash_inputs;if(hash!=HASH||bytes!=payload||size!=input_size||flags)bad_api=1;return crypto==3?-1:0; }
LONG BCryptFinishHash(BCRYPT_HASH_HANDLE hash,PUCHAR out,DWORD size,DWORD flags) { ++hash_finishes;if(hash!=HASH||size!=32||flags)bad_api=1;
    for(unsigned i=0;i<32;++i)out[i]=(BYTE)i;
    return crypto==4?-1:0; }
LONG BCryptDestroyHash(BCRYPT_HASH_HANDLE hash) { ++hash_destroys;if(hash!=HASH)bad_api=1;return crypto==5?-1:0; }
LONG BCryptCloseAlgorithmProvider(BCRYPT_ALG_HANDLE alg,DWORD flags) { ++alg_closes;if(alg!=ALG||flags)bad_api=1;return crypto==6?-1:0; }
BOOL SuiteWorkerReadCurrentIdentityAnchor(SuiteWorkerIdentityAnchor *out) { ++reader_calls;memset(out,0,sizeof(*out));memcpy(out->self.user,&user_sid,sizeof(user_sid));return failure!=1; }
BOOL SuiteWorkerMatchTokenIdentity(const SuiteWorkerIdentityAnchor *a,const SuiteWorkerTokenIdentity *p,int role,uint32_t *out) {
    ++match_calls;*out=0;if(p!=&a->self||role!=SUITE_WORKER_CLIENT_PEER)bad_api=1;if(failure==2)return FALSE;*out=0x1e;return TRUE; }
HRESULT SHGetFolderPathW(HANDLE hwnd,int csidl,HANDLE token,DWORD flags,wchar_t *out) {
    if(hwnd||token||csidl!=CSIDL_PROGRAM_FILES||flags!=SHGFP_TYPE_CURRENT)bad_api=1;
    if(failure==5)return -1;
    size_t n=wcslen(root);if(n<MAX_PATH)wcscpy(out,root);else for(unsigned i=0;i<MAX_PATH;++i)out[i]='x';return S_OK; }
DWORD GetDriveTypeW(const wchar_t *p) { if(wcscmp(p,L"C:\\"))bad_api=1;return failure==6?4:DRIVE_FIXED; }
BOOL GetVolumeInformationW(const wchar_t *p,wchar_t *name,DWORD n,DWORD *serial,DWORD *max,DWORD *flags,wchar_t *fs,DWORD fsn) {
    if(wcscmp(p,L"C:\\")||name||n||serial||max||fs||fsn)bad_api=1;
    *flags=failure==8?0:FS_PERSISTENT_ACLS;return failure!=7; }
HANDLE CreateFileW(const wchar_t *path,DWORD access,DWORD share,void *sa,DWORD creation,DWORD flags,HANDLE model) {
    ++opens;if(opens>20)return INVALID_HANDLE_VALUE;
    int i=opens-1;wcscpy(paths[i],path);is_directory[i]=(flags&FILE_FLAG_BACKUP_SEMANTICS)!=0;
    last_share[i]=share;last_flags[i]=flags;last_access[i]=access;
    if(sa||model||creation!=OPEN_EXISTING||!(flags&FILE_FLAG_OPEN_REPARSE_POINT)||(share&FILE_SHARE_DELETE))bad_api=1;
    if(is_directory[i]){if(access!=(FILE_LIST_DIRECTORY|READ_CONTROL)||share!=(FILE_SHARE_READ|FILE_SHARE_WRITE)||flags!=(FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS))bad_api=1;}
    else if(access!=(GENERIC_READ|READ_CONTROL)||share!=FILE_SHARE_READ||flags!=(FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN))bad_api=1;
    if(open_fail==opens)return INVALID_HANDLE_VALUE;
    ++live;handle_live[i]=1;return (HANDLE)(uintptr_t)(100+opens);
}
static int Index(HANDLE h) { uintptr_t value=(uintptr_t)h;return value>=101&&value<=120?(int)value-101:-1; }
DWORD GetFileType(HANDLE h) { return Index(h)>=0&&failure!=9?FILE_TYPE_DISK:FILE_TYPE_PIPE; }
BOOL GetFileInformationByHandle(HANDLE h,BY_HANDLE_FILE_INFORMATION *out) {
    int i=Index(h);if(i<0||meta_fail==i+1)return FALSE;memset(out,0,sizeof(*out));
    out->dwFileAttributes=is_directory[i]?FILE_ATTRIBUTE_DIRECTORY:0;
    if(reparse_at==i+1)out->dwFileAttributes|=FILE_ATTRIBUTE_REPARSE_POINT;
    if(wrong_kind==i+1)out->dwFileAttributes^=FILE_ATTRIBUTE_DIRECTORY;
    out->nNumberOfLinks=bad_links?bad_links==1?0:2:1;out->dwVolumeSerialNumber=19;out->nFileIndexLow=(DWORD)i+1;return TRUE;
}
DWORD GetFinalPathNameByHandleW(HANDLE h,wchar_t *out,DWORD capacity,DWORD flags) {
    int i=Index(h);if(i<0||flags||capacity!=MAX_PATH+4){bad_api=1;return 0;}
    if(path_fail==1)return 0;
    wcscpy(out,L"\\\\?\\");wcscat(out,paths[i]);
    if(path_fail==2)return capacity;
    if(path_fail==3)out[4]='D';
    return (DWORD)wcslen(out);
}
int CompareStringOrdinal(const wchar_t *a,int na,const wchar_t *b,int nb,BOOL ignore_case) {
    if(na!=-1||nb!=-1||!ignore_case)bad_api=1;
    return !wcscmp(a,b)?CSTR_EQUAL:1;
}
DWORD GetSecurityInfo(HANDLE h,int kind,DWORD flags,PSID *a,PSID *b,PACL *c,PACL *d,PSECURITY_DESCRIPTOR *out) {
    ++security_reads;if(Index(h)<0||kind!=SE_FILE_OBJECT||flags!=(OWNER_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION)||a||b||c||d)bad_api=1;
    descriptor_index=Index(h)+1;*out=&descriptor;return failure==10?5:ERROR_SUCCESS;
}
BOOL GetFileSizeEx(HANDLE h,LARGE_INTEGER *out) { if(Index(h)<0)return FALSE;out->QuadPart=failure==12?(int64_t)input_size+1:failure==13?((int64_t)1<<32)+input_size:input_size;return failure!=11; }
BOOL SetFilePointerEx(HANDLE h,LARGE_INTEGER pos,LARGE_INTEGER *out,DWORD method) { if(Index(h)<0||pos.QuadPart||out||method!=FILE_BEGIN)bad_api=1;read_offset=0;return failure!=14; }
BOOL ReadFile(HANDLE h,void *out,DWORD bytes,DWORD *read,void *overlapped) {
    ++file_reads;if(Index(h)<0||bytes>16384||read_offset+bytes>input_size||overlapped)bad_api=1;
    memcpy(out,payload+read_offset,bytes);read_offset+=bytes;*read=failure==16?bytes-1:bytes;
    if(failure==17||(failure==18&&read_offset==input_size))((BYTE *)out)[bytes-1]^=1;
    if(failure==19&&read_offset==input_size)*read=bytes-1;
    return failure!=15&&!(failure==20&&read_offset==input_size);
}
BOOL CloseHandle(HANDLE h) { int i=Index(h);++closes;if(i<0)bad_api=1;
    if(close_fail==closes)return FALSE;
    if(i<0||!handle_live[i]){bad_api=1;return FALSE;}
    handle_live[i]=0;--live;return TRUE;
}
static int Empty(const void *data,size_t bytes) { const BYTE *p=data;for(size_t i=0;i<bytes;++i)if(p[i])return 0;return 1; }
static int Rejected(void) {
    SuiteWorkerPinnedPayload out;uint32_t evidence=UINT32_MAX;memset(&out,0x55,sizeof(out));
    CHECK(!SuiteWorkerOpenPinnedPayload((uint16_t)test_feature,payload,input_size,&out,&evidence));
    CHECK(!evidence&&Empty(&out,sizeof(out))&&!bad_api);
    CHECK(closes==opens-(open_fail?1:0));return 0;
}
static int Pinned(void) {
    for(unsigned feature=1;feature<=2;++feature){Reset();test_feature=feature;input_size=feature==1?4096:sizeof(payload);SuiteWorkerPinnedPayload out;uint32_t evidence=UINT32_MAX;
        CHECK(SuiteWorkerOpenPinnedPayload((uint16_t)feature,payload,input_size,&out,&evidence));
        CHECK(evidence==0xf80&&out.count==6&&opens==6&&closes==0&&live==6&&!bad_api);
        CHECK(!wcscmp(paths[0],L"C:\\")&&!wcscmp(paths[1],L"C:\\Program Files"));
        CHECK(!wcscmp(paths[2],L"C:\\Program Files\\TestsSuiteDeviceWorkers"));
        CHECK(!wcscmp(paths[3],L"C:\\Program Files\\TestsSuiteDeviceWorkers\\S-1-5-21-123"));
        CHECK(wcsstr(paths[4],L"\\000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f")!=NULL);
        CHECK(wcsstr(out.image,feature==1?L"\\GuardWorker.exe":L"\\PrismWorker.exe")!=NULL);
        CHECK(!wcscmp(out.image,paths[5])&&out.file.nNumberOfLinks==1&&file_reads==(feature==1?1:3));
        CHECK(!SuiteWorkerPeerEvidenceComplete(evidence,SUITE_WORKER_SERVER_PEER));
        CHECK(!SuiteWorkerPeerEvidenceComplete(evidence|0x3e,SUITE_WORKER_SERVER_PEER));
        CHECK(SuiteWorkerClosePinnedPayload(&out)&&Empty(&out,sizeof(out))&&closes==6&&!live);
        CHECK(SuiteWorkerClosePinnedPayload(&out)&&closes==6);}
    return 0;
}
static int Policy(void) {
    Reset();CHECK(SuiteWorkerStorageDescriptorSafe(&descriptor,FALSE));CHECK(SuiteWorkerStorageDescriptorSafe(&descriptor,TRUE));
    for(int f=1;f<=14;++f){Reset();policy=f;CHECK(!SuiteWorkerStorageDescriptorSafe(&descriptor,FALSE));}
    Reset();policy=15;CHECK(!SuiteWorkerStorageDescriptorSafe(&descriptor,TRUE));
    Reset();CHECK(!SuiteWorkerStorageDescriptorSafe(NULL,FALSE)&&!SuiteWorkerStorageDescriptorSafe(&descriptor,7));
    Reset();owner=&other_sid;CHECK(!SuiteWorkerStorageDescriptorSafe(&descriptor,FALSE));
    Reset();owner=&installer_sid;CHECK(!SuiteWorkerStorageDescriptorSafe(&descriptor,FALSE));CHECK(SuiteWorkerStorageDescriptorSafe(&descriptor,TRUE));
    Reset();acl.AceCount=0;CHECK(!SuiteWorkerStorageDescriptorSafe(&descriptor,0));
    Reset();acl.AceCount=2;memcpy(&aces[1].ace.SidStart,&other_sid,sizeof(other_sid));aces[1].ace.Mask=FILE_GENERIC_READ|FILE_GENERIC_EXECUTE;CHECK(!SuiteWorkerStorageDescriptorSafe(&descriptor,0));
    Reset();memcpy(&aces[0].ace.SidStart,&other_sid,sizeof(other_sid));aces[0].ace.Mask=FILE_GENERIC_READ|FILE_GENERIC_EXECUTE;CHECK(!SuiteWorkerStorageDescriptorSafe(&descriptor,0));
    return 0;
}
static int AceBounds(void) {
    for(int f=0;f<9;++f){Reset();ACE_HEADER *h=&aces[2].ace.Header;
        if(f==0)h->AceType=1;else if(f==1)h->AceType=5;else if(f==2)h->AceType=9;
        else if(f==3)h->AceFlags=0x40;else if(f==4)h->AceSize=15;
        else if(f==5)((BYTE *)&aces[2].ace.SidStart)[1]=16;else if(f==6)h->AceSize=24;else if(f==7)h->AceSize=19;else ((BYTE *)&aces[2].ace.SidStart)[0]=0;
        CHECK(!SuiteWorkerStorageDescriptorSafe(&descriptor,FALSE));}
    Reset();aces[2].ace.Header.AceFlags=INHERIT_ONLY_ACE;CHECK(!SuiteWorkerStorageDescriptorSafe(&descriptor,FALSE));CHECK(SuiteWorkerStorageDescriptorSafe(&descriptor,TRUE));
    Reset();aces[0].ace.Header.AceFlags=INHERIT_ONLY_ACE;CHECK(!SuiteWorkerStorageDescriptorSafe(&descriptor,TRUE));
    return 0;
}
static int AccessBits(void) {
    const DWORD allowed=GENERIC_READ|GENERIC_EXECUTE|FILE_GENERIC_READ|FILE_GENERIC_EXECUTE|SYNCHRONIZE;
    for(unsigned bit=0;bit<32;++bit){Reset();aces[2].ace.Mask=(DWORD)1U<<bit;
        CHECK(!!SuiteWorkerStorageDescriptorSafe(&descriptor,FALSE)==!!(aces[2].ace.Mask&allowed));
        CHECK(!!SuiteWorkerStorageDescriptorSafe(&descriptor,TRUE)==!!(aces[2].ace.Mask&(allowed|FILE_ADD_SUBDIRECTORY)));}
    Reset();aces[2].ace.Mask=FILE_ADD_SUBDIRECTORY;CHECK(!SuiteWorkerStorageDescriptorSafe(&descriptor,FALSE)&&SuiteWorkerStorageDescriptorSafe(&descriptor,TRUE));
    return 0;
}
static int HashFailures(void) {
    BYTE digest[32];
    for(int f=1;f<=6;++f){Reset();crypto=f;memset(digest,0x55,32);CHECK(!SuiteWorkerPayloadDigest(payload,input_size,digest)&&Empty(digest,32)&&!bad_api);
        CHECK(hash_opens==1&&alg_closes==1);if(f!=1)CHECK(hash_destroys==1);}
    Reset();CHECK(SuiteWorkerPayloadDigest(payload,input_size,digest));for(unsigned i=0;i<32;++i)CHECK(digest[i]==i);
    CHECK(!SuiteWorkerPayloadDigest(NULL,input_size,digest)&&Empty(digest,32));
    CHECK(!SuiteWorkerPayloadDigest(payload,0,digest)&&Empty(digest,32));
    CHECK(!SuiteWorkerPayloadDigest(payload,SUITE_WORKER_MAX_PAYLOAD+1,digest)&&Empty(digest,32));
    CHECK(!SuiteWorkerPayloadDigest(payload,input_size,NULL));return 0;
}
static int Paths(void) {
    const wchar_t *bad[]={L"",L"C:\\",L"\\\\server\\share",L"\\\\?\\C:\\Program Files",L"C:Program Files",L"1:\\Program Files",L"C:\\Program Files\\",L"C:\\a\\..\\b",L"C:\\a\\.\\b",L"C:\\a:stream",L"C:\\a/other",L"C:\\a?",L"C:\\a*",L"C:\\a\"",L"C:\\a<",L"C:\\a>",L"C:\\a|",L"C:\\a ",L"C:\\a\n"};
    for(size_t i=0;i<sizeof(bad)/sizeof(bad[0]);++i){Reset();root=bad[i];CHECK(!Rejected());CHECK(!opens);}
    const wchar_t *bad_sid[]={L"..",L"S-1-5-..",L"S-1-5-1/2",L"S-1-5-1\\2",L"S-1-5-",L"S-1--5",L"S-1-5-1:2",L"X-1-5-21-123",L"S-1-5-21-"};
    for(size_t i=0;i<sizeof(bad_sid)/sizeof(bad_sid[0]);++i){Reset();sid_text=bad_sid[i];CHECK(!Rejected());CHECK(!opens);}
    Reset();root=L"C:\\Protected\\Applications";SuiteWorkerPinnedPayload out;uint32_t e=0;
    CHECK(SuiteWorkerOpenPinnedPayload(1,payload,input_size,&out,&e)&&out.count==7);CHECK(SuiteWorkerClosePinnedPayload(&out));
    static wchar_t huge[MAX_PATH+1];for(unsigned i=0;i<MAX_PATH;++i)huge[i]=L'x';huge[MAX_PATH]=0;
    Reset();root=huge;CHECK(!Rejected());CHECK(!opens);
    Reset();sid_text=huge;CHECK(!Rejected());CHECK(!opens);
    static wchar_t deep[MAX_PATH];wcscpy(deep,L"C:");for(unsigned i=0;i<24;++i)wcscat(deep,L"\\x");
    Reset();root=deep;CHECK(!Rejected());CHECK(opens==20&&closes==20&&!live);
    return 0;
}
static int FileFailures(void) {
    for(int n=1;n<=6;++n){Reset();open_fail=n;CHECK(!Rejected());CHECK(!live);
        Reset();meta_fail=n;CHECK(!Rejected());CHECK(!live);
        Reset();reparse_at=n;CHECK(!Rejected());CHECK(!live);
        Reset();wrong_kind=n;CHECK(!Rejected());CHECK(!live);}
    for(int n=3;n<=6;++n){Reset();unprotected_at=n;CHECK(!Rejected());CHECK(!live);}
    for(int n=1;n<=3;++n){Reset();path_fail=n;CHECK(!Rejected());}
    for(int n=1;n<=2;++n){Reset();bad_links=n;CHECK(!Rejected());CHECK(opens==6);}
    for(int n=1;n<=20;++n){Reset();failure=n;CHECK(!Rejected());CHECK(!live);}
    for(int n=1;n<=6;++n){Reset();crypto=n;CHECK(!Rejected());CHECK(!opens);}
    for(int n=1;n<=9;++n){Reset();free_fail_n=n;CHECK(!Rejected());CHECK(!live);}
    return 0;
}
static int ArgumentsCleanup(void) {
    SuiteWorkerPinnedPayload p;uint32_t e;
    Reset();CHECK(!SuiteWorkerOpenPinnedPayload(0,payload,input_size,&p,&e)&&Empty(&p,sizeof(p))&&!e&&!opens);
    CHECK(!SuiteWorkerOpenPinnedPayload(3,payload,input_size,&p,&e)&&!e);
    CHECK(!SuiteWorkerOpenPinnedPayload(1,NULL,input_size,&p,&e)&&!e);
    CHECK(!SuiteWorkerOpenPinnedPayload(1,payload,4095,&p,&e)&&!e);
    CHECK(!SuiteWorkerOpenPinnedPayload(1,payload,SUITE_WORKER_MAX_PAYLOAD+1,&p,&e)&&!e);
    payload[0]='X';CHECK(!SuiteWorkerOpenPinnedPayload(1,payload,input_size,&p,&e)&&!e);payload[0]='M';payload[1]='X';CHECK(!SuiteWorkerOpenPinnedPayload(1,payload,input_size,&p,&e)&&!e);
    e=UINT32_MAX;CHECK(!SuiteWorkerOpenPinnedPayload(1,payload,input_size,NULL,&e)&&!e);
    memset(&p,0x55,sizeof(p));CHECK(!SuiteWorkerOpenPinnedPayload(1,payload,input_size,&p,NULL)&&Empty(&p,sizeof(p)));
    CHECK(!SuiteWorkerClosePinnedPayload(NULL));CHECK(!reader_calls&&!hash_opens);
    Reset();CHECK(SuiteWorkerOpenPinnedPayload(1,payload,input_size,&p,&e));close_fail=1;
    CHECK(!SuiteWorkerClosePinnedPayload(&p)&&Empty(&p,sizeof(p))&&closes==6&&live==1);
    /* Reported CloseHandle failure proves attempts/refusal, NOT OS release. */
    Reset();failure=17;close_fail=1;CHECK(!Rejected());CHECK(live==1);
    return 0;
}
int main(int argc,char **argv) {
    if(argc!=2)return 2;
    int result=2;
    if(!strcmp(argv[1],"pinned-payload"))result=Pinned();else if(!strcmp(argv[1],"descriptor-policy"))result=Policy();
    else if(!strcmp(argv[1],"ace-bounds"))result=AceBounds();else if(!strcmp(argv[1],"access-bits"))result=AccessBits();
    else if(!strcmp(argv[1],"hash-failures"))result=HashFailures();else if(!strcmp(argv[1],"paths-and-identity"))result=Paths();
    else if(!strcmp(argv[1],"file-failures"))result=FileFailures();else if(!strcmp(argv[1],"arguments-and-cleanup"))result=ArgumentsCleanup();
    if(!result)printf("PASS protected worker storage %s\n",argv[1]);
    return result;
}
