/* The real staged control codec, not an installed worker, pipe or device test. */
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../shared/win32/protected_worker_protocol.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL %s:%d: %s\n", __func__, __LINE__, #x); return 1; } } while (0)

static const unsigned char golden_hello[24] = {
    0x54,0x53,0x44,0x57, 0x01,0x00, 0x18,0x00,
    0x18,0x00,0x00,0x00, 0x01,0x00, 0x01,0x00,
    0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00
};
static void put16(unsigned char *p, unsigned value) {
    p[0] = (unsigned char)value; p[1] = (unsigned char)(value >> 8);
}
static void put32(unsigned char *p, uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) p[i] = (unsigned char)(value >> (8 * i));
}
static void packet(unsigned char *p, unsigned feature, unsigned control, uint64_t sequence) {
    memcpy(p, golden_hello, 24);
    put16(p + 12, feature); put16(p + 14, control);
    for (unsigned i = 0; i < 8; ++i) p[16 + i] = (unsigned char)(sequence >> (8 * i));
}
static int empty(const void *p, size_t n) {
    const unsigned char *bytes = p;
    for (size_t i = 0; i < n; ++i) if (bytes[i]) return 0;
    return 1;
}
static int rejected_decode(const void *p, size_t n) {
    SuiteWorkerRequest result;
    memset(&result, 0x55, sizeof(result));
    CHECK(!SuiteWorkerDecodeRequest(p, n, &result));
    CHECK(empty(&result, sizeof(result)));
    return 0;
}
static int rejected_channel(SuiteWorkerChannel *channel, const void *p, size_t n) {
    SuiteWorkerRequest result;
    memset(&result, 0x55, sizeof(result));
    CHECK(!SuiteWorkerChannelAccept(channel, p, n, &result));
    CHECK(empty(&result, sizeof(result)));
    CHECK(empty(channel, sizeof(*channel)));
    return 0;
}
static int begin(SuiteWorkerChannel *channel, unsigned feature) {
    CHECK(SuiteWorkerChannelBegin(channel, (uint16_t)feature, 0x001fU));
    CHECK(channel->state == SUITE_WORKER_CHANNEL_NEW && channel->feature == feature && !channel->last_sequence);
    return 0;
}
static int hello(SuiteWorkerChannel *channel, unsigned feature) {
    unsigned char p[24]; SuiteWorkerRequest result;
    CHECK(begin(channel, feature) == 0); packet(p, feature, 1, 1);
    CHECK(SuiteWorkerChannelAccept(channel, p, sizeof(p), &result));
    CHECK(channel->state == SUITE_WORKER_CHANNEL_BOUND && channel->last_sequence == 1);
    CHECK(result.feature == feature && result.control == 1 && result.sequence == 1);
    CHECK(result.device_capabilities == 0 && result.backend_ready == 0);
    return 0;
}

static int wire_golden(void) {
    unsigned char unaligned[40], original[40]; SuiteWorkerRequest result;
    CHECK(SUITE_WORKER_REQUEST_BYTES == 24 && SUITE_WORKER_WIRE_VERSION == 1);
    for (unsigned feature = 1; feature <= 2; ++feature) {
        for (unsigned offset = 0; offset < 8; ++offset) {
            memset(unaligned, 0xa5, sizeof(unaligned));
            memcpy(unaligned + offset, golden_hello, 24); unaligned[offset + 12] = (unsigned char)feature;
            memcpy(original, unaligned, sizeof(original));
            CHECK(SuiteWorkerDecodeRequest(unaligned + offset, 24, &result));
            CHECK(result.feature == feature && result.control == 1 && result.sequence == 1);
            CHECK(!result.device_capabilities && !result.backend_ready);
            CHECK(memcmp(original, unaligned, sizeof(original)) == 0);
        }
    }
    /* Independent literal, not the packet writer: all eight sequence bytes and
       both halves of the little-endian read must survive without truncation. */
    unsigned char high[] = {0x54,0x53,0x44,0x57,1,0,24,0,24,0,0,0,2,0,2,0,
                           0xdd,0xcc,0xbb,0xaa,0x55,0x66,0x77,0x88};
    CHECK(SuiteWorkerDecodeRequest(high, sizeof(high), &result));
    CHECK(result.feature == 2 && result.control == 2 && result.sequence == UINT64_C(0x88776655aabbccdd));
    CHECK(SuiteWorkerRead32(high + 16) == UINT32_C(0xaabbccdd));
    CHECK(SuiteWorkerRead16(high + 16) == 0xccdd);
    return 0;
}
static int wire_length(void) {
    unsigned char p[80]; memset(p, 0, sizeof(p)); memcpy(p, golden_hello, 24);
    for (size_t n = 0; n < sizeof(p); ++n) {
        if (n != 24) CHECK(rejected_decode(p, n) == 0);
    }
    CHECK(rejected_decode(NULL, 24) == 0);
    CHECK(rejected_decode(NULL, 0) == 0);
    CHECK(rejected_decode(p, SIZE_MAX) == 0);
    CHECK(rejected_decode(p, UINT32_MAX) == 0);
    CHECK(!SuiteWorkerDecodeRequest(p, 24, NULL));
    return 0;
}
static int wire_header(void) {
    unsigned char p[24]; SuiteWorkerRequest result;
    for (unsigned i = 0; i < 12; ++i) {
        memcpy(p, golden_hello, 24); p[i] ^= 1;
        CHECK(rejected_decode(p, sizeof(p)) == 0);
    }
    for (unsigned v = 0; v <= 65535; ++v) {
        memcpy(p, golden_hello, 24); put16(p + 4, v);
        CHECK((SuiteWorkerDecodeRequest(p, sizeof(p), &result) != 0) == (v == 1));
    }
    const uint32_t lengths[] = {0,1,23,24,25,256,65535,65536,UINT32_MAX};
    for (unsigned i = 0; i < sizeof(lengths)/sizeof(lengths[0]); ++i) {
        memcpy(p, golden_hello, 24); put32(p + 8, lengths[i]);
        CHECK((SuiteWorkerDecodeRequest(p, sizeof(p), &result) != 0) == (lengths[i] == 24));
        memcpy(p, golden_hello, 24); put16(p + 6, (unsigned)lengths[i]);
        CHECK((SuiteWorkerDecodeRequest(p, sizeof(p), &result) != 0) == ((uint16_t)lengths[i] == 24));
    }
    packet(p, 1, 1, 0); CHECK(rejected_decode(p, 24) == 0);
    return 0;
}
static int wire_allowlist(void) {
    unsigned char p[24]; SuiteWorkerRequest result;
    for (unsigned v = 0; v <= 65535; ++v) {
        packet(p, v, 1, 1);
        int accepted = SuiteWorkerDecodeRequest(p, 24, &result);
        CHECK((accepted != 0) == (v == 1 || v == 2));
        if (!accepted) CHECK(empty(&result, sizeof(result)));
    }
    for (unsigned feature = 1; feature <= 2; ++feature) {
        for (unsigned v = 0; v <= 65535; ++v) {
            packet(p, feature, v, 1);
            int accepted = SuiteWorkerDecodeRequest(p, 24, &result);
            CHECK((accepted != 0) == (v >= 1 && v <= 3));
            if (accepted) CHECK(result.control == v && result.feature == feature);
            else CHECK(empty(&result, sizeof(result)));
        }
    }
    return 0;
}
static int peer_evidence(void) {
    /* Synthetic evidence-completeness tests only. No Windows peer is queried
       here; a complete bitmask is NOT proof that the native facts are true. */
    CHECK(SUITE_WORKER_LOCAL_PIPE == 1 && SUITE_WORKER_SAME_USER == 2);
    CHECK(SUITE_WORKER_SAME_LOGON == 4 && SUITE_WORKER_SAME_SESSION == 8);
    CHECK(SUITE_WORKER_MINIMUM_MEDIUM == 16 && SUITE_WORKER_HIGH_SERVER == 32);
    CHECK(SUITE_WORKER_EXPECTED_IMAGE == 64 && SUITE_WORKER_PINNED_BYTES == 128);
    CHECK(SUITE_WORKER_PROTECTED_FILE == 256 && SUITE_WORKER_PROTECTED_PARENTS == 512);
    CHECK(SUITE_WORKER_NO_REPARSE == 1024 && SUITE_WORKER_SINGLE_LINK == 2048);
    for (uint32_t bits = 0; bits < 8192; ++bits) {
        for (int role = 0; role <= 1; ++role) {
            uint32_t needed = role == 1 ? 0xfffU : 0x1fU;
            int expected = !(bits & ~0xfffU) && (bits & needed) == needed;
            CHECK((SuiteWorkerPeerEvidenceComplete(bits, role) != 0) == expected);
        }
    }
    CHECK(!SuiteWorkerPeerEvidenceComplete(UINT32_MAX, 0));
    CHECK(!SuiteWorkerPeerEvidenceComplete(UINT32_MAX, 1));
    const int bad_roles[] = {-2,-1,2,3,INT_MAX};
    for (unsigned i = 0; i < sizeof(bad_roles)/sizeof(bad_roles[0]); ++i)
        CHECK(!SuiteWorkerPeerEvidenceComplete(0xfffU, bad_roles[i]));
    return 0;
}
static int channel_lifecycle(void) {
    unsigned char p[24]; SuiteWorkerChannel channel; SuiteWorkerRequest result;
    for (unsigned feature = 1; feature <= 2; ++feature) {
        CHECK(hello(&channel, feature) == 0);
        for (uint64_t sequence = 2; sequence < 10002; ++sequence) {
            packet(p, feature, 2, sequence);
            CHECK(SuiteWorkerChannelAccept(&channel, p, 24, &result));
            CHECK(channel.state == SUITE_WORKER_CHANNEL_BOUND && channel.last_sequence == sequence);
            CHECK(result.sequence == sequence && result.control == 2 && result.feature == feature);
            CHECK(!result.device_capabilities && !result.backend_ready);
        }
        packet(p, feature, 3, 10002);
        CHECK(SuiteWorkerChannelAccept(&channel, p, 24, &result));
        CHECK(result.control == 3 && result.sequence == 10002);
        CHECK(empty(&channel, sizeof(channel)));
        packet(p, feature, 1, 1); CHECK(rejected_channel(&channel, p, 24) == 0);
    }
    SuiteWorkerChannelClose(NULL);
    return 0;
}
static int channel_reject(void) {
    unsigned char p[24]; SuiteWorkerChannel channel; SuiteWorkerRequest result;
    for (unsigned feature = 1; feature <= 2; ++feature) {
        for (unsigned control = 1; control <= 4; ++control) {
            CHECK(begin(&channel, feature) == 0); packet(p, feature, control, 1);
            if (control != 1) CHECK(rejected_channel(&channel, p, 24) == 0);
        }
        CHECK(hello(&channel, feature) == 0); packet(p, feature, 1, 2);
        CHECK(rejected_channel(&channel, p, 24) == 0);
        CHECK(hello(&channel, feature) == 0); packet(p, 3-feature, 2, 2);
        CHECK(rejected_channel(&channel, p, 24) == 0);
        CHECK(hello(&channel, feature) == 0); packet(p, feature, 2, 2); p[0] = 0;
        CHECK(rejected_channel(&channel, p, 24) == 0);
        CHECK(hello(&channel, feature) == 0); packet(p, feature, 2, 2);
        CHECK(rejected_channel(&channel, p, 23) == 0);
        CHECK(hello(&channel, feature) == 0);
        CHECK(!SuiteWorkerChannelAccept(&channel, p, 24, NULL)); CHECK(empty(&channel, sizeof(channel)));
        memset(&result, 0x55, sizeof(result));
        CHECK(!SuiteWorkerChannelAccept(NULL, p, 24, &result)); CHECK(empty(&result, sizeof(result)));
        CHECK(hello(&channel, feature) == 0); CHECK(rejected_channel(&channel, NULL, 24) == 0);
        memset(&channel, 0, sizeof(channel)); CHECK(rejected_channel(&channel, golden_hello, 24) == 0);
        CHECK(begin(&channel, feature) == 0); channel.state = 77;
        CHECK(rejected_channel(&channel, golden_hello, 24) == 0);
    }
    const unsigned bad_features[] = {0,3,65535};
    for (unsigned i = 0; i < sizeof(bad_features)/sizeof(bad_features[0]); ++i) {
        memset(&channel, 0x55, sizeof(channel));
        CHECK(!SuiteWorkerChannelBegin(&channel, (uint16_t)bad_features[i], 0x1f));
        CHECK(empty(&channel, sizeof(channel)));
    }
    for (unsigned bit = 0; bit < 5; ++bit) {
        memset(&channel, 0x55, sizeof(channel));
        CHECK(!SuiteWorkerChannelBegin(&channel, 1, 0x1fU ^ (1U << bit)));
        CHECK(empty(&channel, sizeof(channel)));
    }
    CHECK(!SuiteWorkerChannelBegin(NULL, 1, 0x1f));
    CHECK(SuiteWorkerChannelBegin(&channel, 1, 0x1f));
    return 0;
}
static int channel_sequence(void) {
    unsigned char p[24]; SuiteWorkerChannel channel; SuiteWorkerRequest result;
    const uint64_t bad_sequences[] = {0,1,3,UINT64_MAX};
    for (unsigned feature = 1; feature <= 2; ++feature) {
        for (unsigned i = 0; i < sizeof(bad_sequences)/sizeof(bad_sequences[0]); ++i) {
            CHECK(hello(&channel, feature) == 0); packet(p, feature, 2, bad_sequences[i]);
            CHECK(rejected_channel(&channel, p, 24) == 0);
        }
        CHECK(begin(&channel, feature) == 0); packet(p, feature, 1, 2);
        CHECK(rejected_channel(&channel, p, 24) == 0);
        CHECK(hello(&channel, feature) == 0); channel.last_sequence = UINT64_MAX - 1;
        packet(p, feature, 2, UINT64_MAX);
        CHECK(SuiteWorkerChannelAccept(&channel, p, 24, &result));
        CHECK(result.sequence == UINT64_MAX && channel.last_sequence == UINT64_MAX);
        packet(p, feature, 2, 0); CHECK(rejected_channel(&channel, p, 24) == 0);
    }
    return 0;
}
static int inert_backend(void) {
    unsigned char p[24]; SuiteWorkerChannel channel; SuiteWorkerRequest result;
    const unsigned prohibited[] = {0,4,0x100,0x101,0x200,0x201,0x7fff,0x8001,0xffff};
    for (unsigned feature = 1; feature <= 2; ++feature) {
        for (unsigned control = 1; control <= 3; ++control) {
            packet(p, feature, control, 1);
            CHECK(SuiteWorkerDecodeRequest(p, 24, &result));
            CHECK(result.device_capabilities == 0 && result.backend_ready == 0);
        }
        for (unsigned i = 0; i < sizeof(prohibited)/sizeof(prohibited[0]); ++i) {
            CHECK(hello(&channel, feature) == 0); packet(p, feature, prohibited[i], 2);
            CHECK(rejected_channel(&channel, p, 24) == 0);
        }
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "One isolated scenario name required\n"); return 2; }
    int result = 2;
    if (!strcmp(argv[1], "wire-golden")) result = wire_golden();
    else if (!strcmp(argv[1], "wire-length")) result = wire_length();
    else if (!strcmp(argv[1], "wire-header")) result = wire_header();
    else if (!strcmp(argv[1], "wire-allowlist")) result = wire_allowlist();
    else if (!strcmp(argv[1], "peer-evidence")) result = peer_evidence();
    else if (!strcmp(argv[1], "channel-lifecycle")) result = channel_lifecycle();
    else if (!strcmp(argv[1], "channel-reject")) result = channel_reject();
    else if (!strcmp(argv[1], "channel-sequence")) result = channel_sequence();
    else if (!strcmp(argv[1], "inert-backend")) result = inert_backend();
    if (!result) printf("PASS protected worker protocol %s\n", argv[1]);
    else if (result == 2) fprintf(stderr, "Unknown isolated scenario\n");
    return result;
}
