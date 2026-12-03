/* Fixed-size numeric-only trace appended to the existing async lamp preview.
   No raw sensor data, strings, history, permissions or executable content.
   A1: 78 big-endian 16-bit words encoded as hex + rolling checksum + LF. */
#ifndef KBL_ALIVE_TRACE_H
#define KBL_ALIVE_TRACE_H
#define ALIVE_TRACE_WORDS 78
#define ALIVE_TRACE_LENGTH (4 + ALIVE_TRACE_WORDS * 4 + 4 + 1)
typedef struct {
    int flags, mode, candidate, position, goal, velocity, split, pace;
    int input[10], hidden[12], score[4], action[3];
} AliveGroupTrace;
typedef struct {
    int mask, live[3];
    AliveGroupTrace group[2];
} AliveTrace;
static int AliveHex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}
static int AliveReadWord(const char *p) {
    int value = 0;
    for (int i = 0; i < 4; i++) {
        int digit = AliveHex(p[i]);
        if (digit < 0) return -1;
        value = value * 16 + digit;
    }
    return value;
}
static int ParseAliveTrace(const char *text, size_t length, AliveTrace *out) {
    if (!text || length != ALIVE_TRACE_LENGTH || memcmp(text, "\nA1:", 4) || text[length - 1] != '\n') return 0;
    int word[ALIVE_TRACE_WORDS];unsigned check = 0;
    for (int i = 0; i < ALIVE_TRACE_WORDS; i++) {
        word[i] = AliveReadWord(text + 4 + i * 4);
        if (word[i] < 0) return 0;
        check = (check * 31u + (unsigned)word[i]) & 65535u;
    }
    if (AliveReadWord(text + 4 + ALIVE_TRACE_WORDS * 4) != (int)check) return 0;
    AliveTrace trace;memset(&trace, 0, sizeof(trace));
    if (word[0] > 15) return 0;
    trace.mask = word[0];
    for (int i = 0; i < 3; i++) {if (word[i + 1] > 1000) return 0;trace.live[i] = word[i + 1];}
    int k = 4;
    for (int z = 0; z < 2; z++) {
        AliveGroupTrace *g = &trace.group[z];
        g->flags=word[k++];g->mode=word[k++];g->candidate=word[k++];
        if (g->flags > 15 || g->mode > 4 || g->candidate > 4 || ((g->flags & 1) != 0) != (g->mode != 0) || ((g->flags & 1) != 0) != (g->candidate != 0)) return 0;
        g->position=word[k++];g->goal=word[k++];g->velocity=word[k++]-1000;
        g->split=word[k++];g->pace=word[k++];
        if (g->position>1000 || g->goal>1000 || g->velocity < -1000 || g->velocity>1000 || g->split>1000 || g->pace>1000) return 0;
        for (int i=0;i<10;i++) {if (word[k]>1000) return 0;g->input[i]=word[k++];}
        for (int i=0;i<12;i++) {if (word[k]>2000) return 0;g->hidden[i]=word[k++]-1000;}
        for (int i=0;i<4;i++) {if (word[k]>1000) return 0;g->score[i]=word[k++];}
        for (int i=0;i<3;i++) {if (word[k]>1000) return 0;g->action[i]=word[k++];}
    }
    *out = trace; /* all-or-nothing: partial/corrupt snapshots never become live */
    return 1;
}
#endif
