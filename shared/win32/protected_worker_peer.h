/* Staged connected-pipe token sampling, NOT a transport or authorization gate.
   Neither application includes this module. The caller owns the pipe and must
   freshly sample the actual sender after EACH bounded message; never cache a
   prior message's effective token. No LOCAL_PIPE or image/storage evidence is
   produced here. Remote rejection/creation, framing and deadlines are separate.
   See docs/PROTECTED-DEVICE-WORKERS.md before integration. */
#ifndef TESTS_SUITE_PROTECTED_WORKER_PEER_H
#define TESTS_SUITE_PROTECTED_WORKER_PEER_H
#include "protected_worker_identity.h"

typedef struct SuiteWorkerPipePeer {
    SuiteWorkerTokenIdentity token;
    HANDLE process; /* owned query/synchronize handle, NOT permission to act */
    DWORD process_id, pipe_session;
    int role;
} SuiteWorkerPipePeer;

/* role CLIENT_PEER reads the connected client from a server-end message pipe;
   role SERVER_PEER reads the creator process token from a client-end pipe.
   No PID or identity from a packet is accepted. On success retain process for
   later independent image checks; caller must close the result before reuse.
   Out must be fresh/empty. Failure clears it and attempts all owned cleanup.

   Server sampling refuses an already-impersonating thread without changing
   its identity. Once pipe impersonation is attempted, EVERY path reverts.
   Failed RevertToSelf terminates this process rather than continuing under an
   unknown token. No device, file, task or privileged callback runs here. */
BOOL SuiteWorkerReadPipePeer(HANDLE pipe, int role, SuiteWorkerPipePeer *out);

/* Attempts release, clears the entire snapshot even on a reported close
   failure, and reports that failure. Does NOT close the caller's pipe. */
BOOL SuiteWorkerClosePipePeer(SuiteWorkerPipePeer *peer);
#endif
