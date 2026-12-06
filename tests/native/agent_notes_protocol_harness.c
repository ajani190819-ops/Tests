/* Actual native receipt/status parser, with deterministic malformed replies.
   No network, note content, Windows settings, credentials or owner devices. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "notes_protocol_subject.h"

static const char *scenario;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "Notes protocol %s line %d: %s\n", scenario, __LINE__, #c); exit(1); } } while (0)
#define RECEIPT "r_0123456789abcdefABCD_-"
#define WAIT_ID "w_0123456789abcdefABCD_-"

static void saved(void) {
    char receipt[NOTES_ID_CAP];
    CHECK(NotesSavedReply("{\"state\":\"saved\",\"receipt_id\":\"" RECEIPT "\"}", receipt, sizeof(receipt)));
    CHECK(!strcmp(receipt, RECEIPT));
    CHECK(NotesSavedReply(" \r\n{ \"receipt_id\" : \"" RECEIPT "\", \"state\" : \"saved\" }\t", receipt, sizeof(receipt)));
    const char *bad[] = {
        "", "ok", "<html>{\"state\":\"saved\",\"receipt_id\":\"" RECEIPT "\"}</html>",
        "{\"state\":\"saved\"}", "{\"receipt_id\":\"" RECEIPT "\"}",
        "{\"state\":\"read\",\"receipt_id\":\"" RECEIPT "\"}",
        "{\"state\":\"saved\",\"receipt_id\":\"w_0123456789abcdef\"}",
        "{\"state\":\"saved\",\"receipt_id\":\"r_short\"}",
        "{\"state\":\"saved\",\"receipt_id\":\"r_0123456789abcde/\"}",
        "{\"state\":\"saved\",\"receipt_id\":\"r_0123456789abcde?\"}",
        "{\"state\":\"saved\",\"receipt_id\":\"r_0123456789abcde\\u0066\"}",
        "{\"state\":\"saved\",\"state\":\"saved\",\"receipt_id\":\"" RECEIPT "\"}",
        "{\"state\":\"saved\",\"receipt_id\":\"" RECEIPT "\",\"receipt_id\":\"" RECEIPT "\"}",
        "{\"nested\":{\"state\":\"saved\",\"receipt_id\":\"" RECEIPT "\"}}",
        "{\"state\":\"saved\",\"receipt_id\":\"" RECEIPT "\"}garbage",
        "{\"state\":\"saved\",\"receipt_id\":\"" RECEIPT "\"",
        "{\"state\":\"saved\",\"receipt_id\":\"" RECEIPT "\",}",
        "{\"state\":true,\"receipt_id\":\"" RECEIPT "\"}",
        "{\"state\":\"saved\",\"receipt_id\":null}",
        "{\"state\":\"saved\",\"receipt_id\":\"r_0123456789abcdef\",\"x\":[true]}",
        "{\"state\":\"saved\",\"receipt_id\":\"r_0123456789abcdef\",\"x\":\"bad\\q\"}"
    };
    for (size_t i = 0; i < sizeof(bad) / sizeof(*bad); i++)
        CHECK(!NotesSavedReply(bad[i], receipt, sizeof(receipt)));
    for (int cap = 2; cap < (int)strlen(RECEIPT) + 1; cap++) {
        char guarded[NOTES_ID_CAP + 2];
        memset(guarded, '!', sizeof(guarded));
        CHECK(!NotesSavedReply("{\"state\":\"saved\",\"receipt_id\":\"" RECEIPT "\"}", guarded + 1, cap));
        CHECK(guarded[0] == '!' && guarded[cap + 1] == '!');
    }
}

static void read_stage(void) {
    CHECK(NotesReadReply("{\"receipt_id\":\"" RECEIPT "\",\"state\":\"read\",\"saved_at\":\"2026-11-16T00:00:00+00:00\",\"read_at\":\"2026-11-16T00:01:00+00:00\"}", RECEIPT));
    CHECK(!NotesReadReply("{\"receipt_id\":\"" RECEIPT "\",\"state\":\"saved\",\"read_at\":\"later\"}", RECEIPT));
    CHECK(!NotesReadReply("{\"state\":\"read\"}", RECEIPT));
    CHECK(!NotesReadReply("{\"receipt_id\":\"r_different0123456789\",\"state\":\"read\"}", RECEIPT));
    CHECK(!NotesReadReply("{\"receipt_id\":\"" RECEIPT "\",\"state\":\"read\"}", "r_short"));
    CHECK(!NotesReadReply("{\"receipt_id\":\"" RECEIPT "\",\"state\":\"read\"} []", RECEIPT));
    char out[80];
    CHECK(JsonStringField("{\"unrelated\":\"quote: \\\" space \\u0041\",\"state\":\"read\"}", "state", out, sizeof(out)));
    CHECK(!strcmp(out, "read"));
}

static void waiting(void) {
    char id[NOTES_ID_CAP];
    CHECK(NotesWaitingReply("{\"waiting\":true,\"wait_id\":\"" WAIT_ID "\"}", id, sizeof(id)) == 1);
    CHECK(!strcmp(id, WAIT_ID));
    CHECK(NotesWaitingReply("{\"waiting\":false,\"wait_id\":\"\"}", id, sizeof(id)) == 0);
    CHECK(!id[0]);
    CHECK(NotesWaitingReply("{ \"waiting\" : true, \"wait_id\" : \"" WAIT_ID "\" }", id, sizeof(id)) == 1);
    const char *bad[] = { "", "{}", "{\"waiting\":\"true\"}",
        "{\"waiting\":\"true\",\"wait_id\":\"" WAIT_ID "\"}",
        "{\"waiting\":true}", "{\"waiting\":true,\"wait_id\":\"w_short\"}",
        "{\"waiting\":true,\"wait_id\":\"" RECEIPT "\"}",
        "{\"waiting\":true,\"wait_id\":\"" WAIT_ID "\",\"waiting\":false}",
        "{\"waiting\":true,\"wait_id\":\"" WAIT_ID "\",\"wait_id\":\"" WAIT_ID "\"}",
        "{\"waiting\":truegarbage,\"wait_id\":\"" WAIT_ID "\"}",
        "{\"unrelated\":\"waiting:true\"}", "{\"waiting\":false} extra"
    };
    for (size_t i = 0; i < sizeof(bad) / sizeof(*bad); i++)
        CHECK(NotesWaitingReply(bad[i], id, sizeof(id)) == -1);
}

static void bounds(void) {
    CHECK(!NotesTextHasContent(L" \t\r\n\u00a0\u3000")&&!NotesTextHasContent(NULL));
    CHECK(NotesTextHasContent(L"Hello \u96e8")&&NotesTextHasContent(L" \u00e9"));
    CHECK(NOTES_MAX_BYTES == 64000u && NOTES_BATCH_MAX <= 8 && NOTES_RECEIPT_POLL_MAX <= 4);
    CHECK(NotesHealthReplyOk("ok") && NotesHealthReplyOk(" \r\nok\n\t"));
    const char *bad[] = { "", "o", "OK", "okay", "<html>ok</html>", "ok garbage", "true" };
    for (size_t i = 0; i < sizeof(bad) / sizeof(*bad); i++) CHECK(!NotesHealthReplyOk(bad[i]));
    CHECK(NotesReceiptValidW(L"r_0123456789abcdef"));
    CHECK(!NotesReceiptValidW(L"r_short") && !NotesReceiptValidW(L"w_0123456789abcdef"));
    CHECK(!NotesReceiptValidW(L"r_0123456789abcde/") && !NotesReceiptValidW(NULL));
    CHECK(NotesNameValid(L"n-0123456789abcdef.txt"));
    CHECK(NotesNameValid(L"12345678.txt"));
    CHECK(!NotesNameValid(L"1234567.txt") && !NotesNameValid(L"../12345678.txt"));
    CHECK(!NotesNameValid(L"n-12345678.TXT") && !NotesNameValid(L"n-1234/5678.txt"));
    CHECK(!NotesNameValid(L"n-12345678.txt.extra") && !NotesNameValid(NULL));
    char id[NOTES_ID_CAP + 4];
    memset(id, 'a', sizeof(id)); id[0] = 'r'; id[1] = '_'; id[sizeof(id) - 1] = 0;
    CHECK(!NotesIdValid(id, "r_"));
    id[NOTES_ID_CAP - 1] = 0;
    CHECK(NotesIdValid(id, "r_"));
}

static void fuzz(void) {
    unsigned seed = 0x018307u;
    char body[512], receipt[NOTES_ID_CAP + 2], id[NOTES_ID_CAP + 2];
    for (unsigned pass = 0; pass < 25000; pass++) {
        seed = seed * 1664525u + 1013904223u;
        unsigned n = (seed >> 16) % sizeof(body);
        for (unsigned i = 0; i < n; i++) {
            seed = seed * 1664525u + 1013904223u;
            body[i] = (char)((seed >> 16) & 127u);
        }
        body[n] = 0;
        memset(receipt, '!', sizeof(receipt)); memset(id, '!', sizeof(id));
        (void)NotesSavedReply(body, receipt + 1, NOTES_ID_CAP);
        (void)NotesWaitingReply(body, id + 1, NOTES_ID_CAP);
        (void)NotesReadReply(body, RECEIPT);
        CHECK(receipt[0] == '!' && receipt[sizeof(receipt) - 1] == '!');
        CHECK(id[0] == '!' && id[sizeof(id) - 1] == '!');
    }
    const char *base = "{\"receipt_id\":\"" RECEIPT "\",\"state\":\"saved\"}";
    for (size_t n = 0; n < strlen(base); n++) {
        memcpy(body, base, n); body[n] = 0;
        CHECK(!NotesSavedReply(body, receipt, sizeof(receipt)));
    }
}

int main(int argc, char **argv) {
    CHECK(argc == 2); scenario = argv[1];
    if (!strcmp(scenario, "saved")) saved();
    else if (!strcmp(scenario, "read")) read_stage();
    else if (!strcmp(scenario, "waiting")) waiting();
    else if (!strcmp(scenario, "bounds")) bounds();
    else if (!strcmp(scenario, "fuzz")) fuzz();
    else CHECK(0);
    printf("Notes protocol %s passed\n", scenario);
    return 0;
}
