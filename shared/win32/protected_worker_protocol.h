/* Guard/Prism protected-worker control protocol, staged and NOT connected to
   either application. This module opens no pipe, installs no task and performs
   no device operation. Evidence bits are native-adapter postconditions, NEVER
   values accepted from a packet or a substitute for Windows authentication.
   The OS identity, protected-image and pipe adapters are separate work.

   Wire v1 is deliberately control-only: HELLO / STATUS / CLOSE_CONNECTION.
   No Bluetooth command, HID report, path, process ID, code, pointer or arbitrary
   payload is accepted. A successful control decode never means hardware ready.
   See docs/PROTECTED-DEVICE-WORKERS.md before integrating this module. */
#ifndef TESTS_SUITE_PROTECTED_WORKER_PROTOCOL_H
#define TESTS_SUITE_PROTECTED_WORKER_PROTOCOL_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define SUITE_WORKER_WIRE_VERSION 1U
#define SUITE_WORKER_REQUEST_BYTES 24U

enum SuiteWorkerFeature {
    SUITE_WORKER_GUARD = 1,
    SUITE_WORKER_PRISM = 2
};
enum SuiteWorkerControl {
    SUITE_WORKER_HELLO = 1,
    SUITE_WORKER_STATUS = 2,
    SUITE_WORKER_CLOSE_CONNECTION = 3
};

/* These are checked facts supplied by a future native adapter, not wire flags.
   Unknown bits and unknown peer roles fail closed. A client must verify the
   elevated server's exact protected image; a server must verify the actual
   connected client's local user, logon, session and minimum integrity. */
enum SuiteWorkerPeerEvidence {
    SUITE_WORKER_LOCAL_PIPE       = 1U << 0,
    SUITE_WORKER_SAME_USER        = 1U << 1,
    SUITE_WORKER_SAME_LOGON       = 1U << 2,
    SUITE_WORKER_SAME_SESSION     = 1U << 3,
    SUITE_WORKER_MINIMUM_MEDIUM   = 1U << 4,
    SUITE_WORKER_HIGH_SERVER      = 1U << 5,
    SUITE_WORKER_EXPECTED_IMAGE   = 1U << 6,
    SUITE_WORKER_PINNED_BYTES     = 1U << 7,
    SUITE_WORKER_PROTECTED_FILE   = 1U << 8,
    SUITE_WORKER_PROTECTED_PARENTS = 1U << 9,
    SUITE_WORKER_NO_REPARSE       = 1U << 10,
    SUITE_WORKER_SINGLE_LINK      = 1U << 11
};
#define SUITE_WORKER_COMMON_EVIDENCE 0x001fU
#define SUITE_WORKER_SERVER_EVIDENCE 0x0fffU
#define SUITE_WORKER_KNOWN_EVIDENCE  0x0fffU

enum SuiteWorkerPeerRole {
    SUITE_WORKER_CLIENT_PEER = 0,
    SUITE_WORKER_SERVER_PEER = 1
};

static inline int SuiteWorkerPeerEvidenceComplete(uint32_t evidence, int role) {
    if (role != SUITE_WORKER_CLIENT_PEER && role != SUITE_WORKER_SERVER_PEER) return 0;
    uint32_t required = role == SUITE_WORKER_SERVER_PEER
                      ? SUITE_WORKER_SERVER_EVIDENCE : SUITE_WORKER_COMMON_EVIDENCE;
    return !(evidence & ~SUITE_WORKER_KNOWN_EVIDENCE) &&
           (evidence & required) == required;
}

static inline int SuiteWorkerFeatureValid(uint16_t feature) {
    return feature == SUITE_WORKER_GUARD || feature == SUITE_WORKER_PRISM;
}

static inline uint16_t SuiteWorkerRead16(const unsigned char *p) {
    return (uint16_t)((uint16_t)p[0] | (uint16_t)((uint16_t)p[1] << 8));
}
static inline uint32_t SuiteWorkerRead32(const unsigned char *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static inline uint64_t SuiteWorkerRead64(const unsigned char *p) {
    return (uint64_t)SuiteWorkerRead32(p) | ((uint64_t)SuiteWorkerRead32(p + 4) << 32);
}

/* This struct is an in-process result, NEVER a serialized C/Win32 struct. */
typedef struct SuiteWorkerRequest {
    uint16_t feature;
    uint16_t control;
    uint64_t sequence;
    uint32_t device_capabilities;
    int backend_ready;
} SuiteWorkerRequest;

/* Complete-frame API. A future transport must assemble at most 24 bytes with
   a deadline before calling; a short read is not a partially accepted request.
   Decode into a temporary so every failed call leaves a completely empty out. */
static inline int SuiteWorkerDecodeRequest(const void *data, size_t bytes,
                                           SuiteWorkerRequest *out) {
    if (!out) return 0;
    memset(out, 0, sizeof(*out));
    if (!data || bytes != SUITE_WORKER_REQUEST_BYTES) return 0;
    const unsigned char *p = (const unsigned char *)data;
    if (memcmp(p, "TSDW", 4) != 0 ||
        SuiteWorkerRead16(p + 4) != SUITE_WORKER_WIRE_VERSION ||
        SuiteWorkerRead16(p + 6) != SUITE_WORKER_REQUEST_BYTES ||
        SuiteWorkerRead32(p + 8) != SUITE_WORKER_REQUEST_BYTES) return 0;
    SuiteWorkerRequest request;
    memset(&request, 0, sizeof(request));
    request.feature = SuiteWorkerRead16(p + 12);
    request.control = SuiteWorkerRead16(p + 14);
    request.sequence = SuiteWorkerRead64(p + 16);
    if (!SuiteWorkerFeatureValid(request.feature) ||
        (request.control != SUITE_WORKER_HELLO && request.control != SUITE_WORKER_STATUS &&
         request.control != SUITE_WORKER_CLOSE_CONNECTION) || !request.sequence) return 0;
    /* Explicitly unavailable: adding a device adapter needs a separate review
       and protocol revision, not a successful HELLO or a capability guess. */
    request.device_capabilities = 0;
    request.backend_ready = 0;
    *out = request;
    return 1;
}

enum SuiteWorkerChannelState {
    SUITE_WORKER_CHANNEL_CLOSED = 0, /* zero-initialized memory is inert */
    SUITE_WORKER_CHANNEL_NEW = 1,
    SUITE_WORKER_CHANNEL_BOUND = 2
};
typedef struct SuiteWorkerChannel {
    uint16_t feature;
    unsigned state;
    uint64_t last_sequence;
} SuiteWorkerChannel;

static inline void SuiteWorkerChannelClose(SuiteWorkerChannel *channel) {
    if (channel) memset(channel, 0, sizeof(*channel));
}

/* Call only for a newly established, independently authenticated connection.
   This function checks evidence completeness; it does NOT produce evidence.
   A rejected/closed connection cannot be resumed by another packet. */
static inline int SuiteWorkerChannelBegin(SuiteWorkerChannel *channel, uint16_t feature,
                                          uint32_t client_evidence) {
    if (!channel) return 0;
    SuiteWorkerChannelClose(channel);
    if (!SuiteWorkerFeatureValid(feature) ||
        !SuiteWorkerPeerEvidenceComplete(client_evidence, SUITE_WORKER_CLIENT_PEER)) return 0;
    channel->feature = feature;
    channel->state = SUITE_WORKER_CHANNEL_NEW;
    return 1;
}

static inline int SuiteWorkerChannelAccept(SuiteWorkerChannel *channel, const void *data,
                                           size_t bytes, SuiteWorkerRequest *out) {
    SuiteWorkerRequest request;
    if (out) memset(out, 0, sizeof(*out));
    if (!channel || !out ||
        (channel->state != SUITE_WORKER_CHANNEL_NEW && channel->state != SUITE_WORKER_CHANNEL_BOUND) ||
        !SuiteWorkerDecodeRequest(data, bytes, &request) || request.feature != channel->feature ||
        channel->last_sequence == UINT64_MAX || request.sequence != channel->last_sequence + 1U ||
        (channel->state == SUITE_WORKER_CHANNEL_NEW && request.control != SUITE_WORKER_HELLO) ||
        (channel->state == SUITE_WORKER_CHANNEL_BOUND && request.control == SUITE_WORKER_HELLO)) {
        SuiteWorkerChannelClose(channel);
        return 0;
    }
    channel->last_sequence = request.sequence;
    channel->state = SUITE_WORKER_CHANNEL_BOUND;
    if (request.control == SUITE_WORKER_CLOSE_CONNECTION) SuiteWorkerChannelClose(channel);
    *out = request;
    return 1;
}

#endif
