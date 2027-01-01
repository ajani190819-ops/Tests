/* Actual connected endpoint APIs, staged independently of apps and transport.
   An OS pipe PID and token snapshot alone are NOT protected worker identity. */
#include <string.h>
#include "protected_worker_peer.h"

static BOOL SwPipeEnd(HANDLE pipe, int role) {
    DWORD flags = 0;
    if (!pipe || pipe == INVALID_HANDLE_VALUE ||
        (role != SUITE_WORKER_CLIENT_PEER && role != SUITE_WORKER_SERVER_PEER) ||
        GetFileType(pipe) != FILE_TYPE_PIPE ||
        !GetNamedPipeInfo(pipe, &flags, NULL, NULL, NULL)) return FALSE;
    return (flags & PIPE_TYPE_MESSAGE) &&
           !!(flags & PIPE_SERVER_END) == (role == SUITE_WORKER_CLIENT_PEER);
}

static BOOL SwPipeEndpoint(HANDLE pipe, int role, DWORD *pid, DWORD *session) {
    *pid = 0; *session = 0;
    return (role == SUITE_WORKER_CLIENT_PEER
        ? GetNamedPipeClientProcessId(pipe, pid) && GetNamedPipeClientSessionId(pipe, session)
        : GetNamedPipeServerProcessId(pipe, pid) && GetNamedPipeServerSessionId(pipe, session)) && *pid != 0;
}

/* Not recoverable. A worker must never return to its loop after failed token
   reversion. ExitProcess remains the terminating fallback if termination fails. */
static void SwPipeRevertOrTerminate(void) {
    if (!RevertToSelf()) {
        TerminateProcess(GetCurrentProcess(), ERROR_CANNOT_IMPERSONATE);
        ExitProcess(ERROR_CANNOT_IMPERSONATE);
    }
}

static BOOL SwPipeClientToken(HANDLE pipe, SuiteWorkerTokenIdentity *out) {
    HANDLE token = NULL;
    /* Do not discard an unrelated caller impersonation, even on refusal. */
    if (OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &token)) {
        if (token && token != INVALID_HANDLE_VALUE) CloseHandle(token);
        return FALSE;
    }
    if (GetLastError() != ERROR_NO_TOKEN) return FALSE;
    if (token && token != INVALID_HANDLE_VALUE) {
        CloseHandle(token);
        return FALSE;
    }
    BOOL attempted = ImpersonateNamedPipeClient(pipe);
    BOOL ok = attempted && OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &token) &&
              SuiteWorkerReadTokenIdentity(token, out) &&
              out->token_type == TokenImpersonation &&
              out->impersonation_level == SecurityIdentification;
    /* Revert before even closing handles. No success, failure or cleanup path
       after the attempt may continue with the impersonation still active. */
    SwPipeRevertOrTerminate();
    if (token && token != INVALID_HANDLE_VALUE) if (!CloseHandle(token)) ok = FALSE;
    return ok;
}

BOOL SuiteWorkerClosePipePeer(SuiteWorkerPipePeer *peer) {
    if (!peer) return FALSE;
    HANDLE process = peer->process;
    memset(peer, 0, sizeof(*peer));
    return !process || (process != INVALID_HANDLE_VALUE && CloseHandle(process));
}

BOOL SuiteWorkerReadPipePeer(HANDLE pipe, int role, SuiteWorkerPipePeer *out) {
    if (!out) return FALSE;
    memset(out, 0, sizeof(*out));
    if (!SwPipeEnd(pipe, role)) return FALSE;
    SuiteWorkerPipePeer peer;
    memset(&peer, 0, sizeof(peer));
    if (!SwPipeEndpoint(pipe, role, &peer.process_id, &peer.pipe_session)) return FALSE;
    /* The numeric ID comes ONLY from this pipe. Pin a process object; never
       export a bare PID as authorization or permission to terminate a process. */
    peer.process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, peer.process_id);
    if (!peer.process || peer.process == INVALID_HANDLE_VALUE) return FALSE;
    BOOL ok = GetProcessId(peer.process) == peer.process_id &&
              WaitForSingleObject(peer.process, 0) == WAIT_TIMEOUT;
    if (ok && role == SUITE_WORKER_CLIENT_PEER) ok = SwPipeClientToken(pipe, &peer.token);
    else if (ok) {
        HANDLE token = NULL;
        ok = OpenProcessToken(peer.process, TOKEN_QUERY, &token) &&
             SuiteWorkerReadTokenIdentity(token, &peer.token) && peer.token.token_type == TokenPrimary;
        if (token && token != INVALID_HANDLE_VALUE) if (!CloseHandle(token)) ok = FALSE;
    }
    DWORD pid = 0, session = 0;
    ok = ok && peer.token.session == peer.pipe_session &&
         SwPipeEndpoint(pipe, role, &pid, &session) && pid == peer.process_id && session == peer.pipe_session &&
         GetProcessId(peer.process) == peer.process_id && WaitForSingleObject(peer.process, 0) == WAIT_TIMEOUT;
    if (!ok) {
        SuiteWorkerClosePipePeer(&peer);
        return FALSE;
    }
    peer.role = role;
    *out = peer;
    return TRUE;
}
