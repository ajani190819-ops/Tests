/* Fixed-size numeric-only trace appended to the existing async lamp preview.
   No raw sensor data, strings, history, permissions or executable content.
   A4: 136 big-endian 16-bit words encoded as hex + rolling checksum + LF. */
#ifndef KBL_ALIVE_TRACE_H
#define KBL_ALIVE_TRACE_H
#define ALIVE_TRACE_WORDS 136
#define ALIVE_TRACE_LENGTH (4 + ALIVE_TRACE_WORDS * 4 + 4 + 1)
typedef struct {
    int flags, mode, candidate, position, goal, velocity, split, pace;
    int input[10], hidden[12], score[4], action[3];
    int energy, interest, habituation, novelty, depth, night, stage, reason, event;
    int commit, targetAge, sleepLeft, eventAge, target, behaviour, drive[4];
} AliveGroupTrace;
typedef struct {
    int mask, live[3], clock, nightStart, nightEnd, barFront;
    int headTracking, cameraMirror, headState, headX, headY, headW, headH, headCount, headAge;
    AliveGroupTrace group[2];
    int owner, soundLevel, rhythm, startle, listeningStyle, boredom, engagement;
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
    if (!text || length != ALIVE_TRACE_LENGTH || memcmp(text, "\nA4:", 4) || text[length - 1] != '\n') return 0;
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
    trace.clock=word[4];trace.nightStart=word[5];trace.nightEnd=word[6];trace.barFront=word[7];
    if (trace.clock>1 || trace.nightStart>23 || trace.nightEnd>23 || trace.barFront>999) return 0;
    int k = 8;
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
        g->energy=word[k++];g->interest=word[k++];g->habituation=word[k++];g->novelty=word[k++];g->depth=word[k++];g->night=word[k++];
        if (g->energy>1000 || g->interest>1000 || g->habituation>1000 || g->novelty>1000 || g->depth>1000 || g->night>1000) return 0;
        g->stage=word[k++];g->reason=word[k++];g->event=word[k++];
        if (g->stage>4 || g->reason>13 || g->event>13) return 0;
        g->commit=word[k++];g->targetAge=word[k++];g->sleepLeft=word[k++];g->eventAge=word[k++];
        if (g->commit>6000 || g->targetAge>6000 || g->sleepLeft>6000 || g->eventAge>6000) return 0;
        g->target=word[k++];g->behaviour=word[k++];
        if (g->target>7 || g->behaviour>4 || ((g->flags & 1) != 0) != (g->behaviour != 0)) return 0;
        for (int i=0;i<4;i++) {if (word[k]>1000) return 0;g->drive[i]=word[k++];}
    }
    trace.headTracking=word[k++];trace.cameraMirror=word[k++];trace.headState=word[k++];
    trace.headX=word[k++];trace.headY=word[k++];trace.headW=word[k++];trace.headH=word[k++];
    trace.headCount=word[k++];trace.headAge=word[k++];
    if (trace.headTracking>1 || trace.cameraMirror>1 || trace.headState>8 || trace.headCount>16 || trace.headAge>1000 ||
        trace.headX>1000 || trace.headY>1000 || trace.headW>1000 || trace.headH>1000) return 0;
    if (trace.headState==3 && (!trace.headTracking || !(trace.mask&8) || !trace.headCount || trace.headAge>750 ||
        !trace.headW || !trace.headH || 2*trace.headX<trace.headW-2 || 2*trace.headY<trace.headH-2 ||
        2*trace.headX+trace.headW>2002 || 2*trace.headY+trace.headH>2002)) return 0;
    if (trace.headState!=3 && (trace.headX || trace.headY || trace.headW || trace.headH)) return 0;
    for(int z=0;z<2;z++) if(trace.group[z].target==7 && (!trace.headTracking || !(trace.mask&8))) return 0;
    trace.owner=word[k++];trace.soundLevel=word[k++];trace.rhythm=word[k++];trace.startle=word[k++];
    trace.listeningStyle=word[k++];trace.boredom=word[k++];trace.engagement=word[k++];
    if(trace.owner>2 || trace.soundLevel>1000 || trace.rhythm>1000 || trace.startle>1000 ||
       trace.listeningStyle>2 || trace.boredom>1000 || trace.engagement>1000) return 0;
    if(!(trace.mask&6) && (trace.soundLevel || trace.rhythm || trace.startle || trace.listeningStyle)) return 0;
    if(!trace.owner && ((trace.group[0].flags&1) || (trace.group[1].flags&1) || trace.soundLevel ||
       trace.rhythm || trace.startle || trace.listeningStyle || trace.boredom || trace.engagement)) return 0;
    *out = trace; /* all-or-nothing: partial/corrupt snapshots never become live */
    return 1;
}
/* Optional independent pose extension. No Alive scores or inferred mood.
   F1: mask, ready, tracked, current, goal; separate checked numeric record. */
#define FACE_TRACE_LENGTH 29
typedef struct {int mask, ready, tracked, position, goal;} FaceTrace;
static inline int ParseFaceTrace(const char *text, size_t length, FaceTrace *out) {
    if (!text || length != FACE_TRACE_LENGTH || memcmp(text,"\nF1:",4) || text[length-1]!='\n') return 0;
    int word[5];unsigned check=0;
    for(int i=0;i<5;i++) {
        word[i]=AliveReadWord(text+4+i*4);
        if(word[i]<0) return 0;
        check=(check*31u+(unsigned)word[i])&65535u;
    }
    if(AliveReadWord(text+24)!=(int)check || word[0]>3 || word[1]>1 || word[2]>1 || word[3]>1000 || word[4]>1000 ||
       (!word[0] && (word[1] || word[2] || word[3] || word[4])) ||
       (!word[1] && (word[2] || word[3] || word[4])) || (!word[2] && word[1] && word[3]!=word[4])) return 0;
    FaceTrace trace={word[0],word[1],word[2],word[3],word[4]};
    *out=trace;return 1;
}
#endif
