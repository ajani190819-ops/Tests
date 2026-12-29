/* ---- DNS query probes: one deadline for connect, write and complete reply.
   Keep sockets NONBLOCKING throughout. A timeout option or MSG_WAITALL on a
   blocking socket is not a total deadline (a peer can drip-feed forever). */
static int BuildQuery(BYTE *buf, WORD id) {
    static const char *labels[3] = { "www", "google", "com" };
    int i = 12;
    buf[0] = (BYTE)(id >> 8); buf[1] = (BYTE)id;
    buf[2] = 0x01; buf[3] = 0x00;   /* RD */
    buf[4] = 0x00; buf[5] = 0x01;   /* 1 question */
    buf[6] = buf[7] = buf[8] = buf[9] = buf[10] = buf[11] = 0;
    for (int k = 0; k < 3; k++) {
        int len = (int)strlen(labels[k]);
        buf[i++] = (BYTE)len;
        memcpy(buf + i, labels[k], (size_t)len);
        i += len;
    }
    buf[i++] = 0;
    buf[i++] = 0x00; buf[i++] = 0x01;   /* A */
    buf[i++] = 0x00; buf[i++] = 0x01;   /* IN */
    return i;
}

static int DnsProbeActive(ULONGLONG deadline) {
    return !InterlockedCompareExchange(&g_exitStop, 0, 0) && GetTickCount64() < deadline;
}

static int DnsWaitSocket(SOCKET s, int writing, ULONGLONG deadline) {
    while (!InterlockedCompareExchange(&g_exitStop, 0, 0)) {
        ULONGLONG now = GetTickCount64();
        if (now >= deadline) return 0;
        ULONGLONG left = deadline - now;
        if (left > 50) left = 50;   /* bounded quit/cancellation observation */
        struct timeval tv;
        tv.tv_sec = 0; tv.tv_usec = (long)(left * 1000);
        fd_set ready, errors;
        FD_ZERO(&ready); FD_SET(s, &ready);
        FD_ZERO(&errors); FD_SET(s, &errors);
        int n = select(0, writing ? NULL : &ready, writing ? &ready : NULL, &errors, &tv);
        if (n == SOCKET_ERROR || FD_ISSET(s, &errors)) return 0;
        if (n > 0 && FD_ISSET(s, &ready)) return DnsProbeActive(deadline);
    }
    return 0;
}

/* TCP permits short writes/reads, including its two-byte length prefix.
   UDP must remain one whole datagram, never several partial sends. */
static int DnsTransfer(SOCKET s, char *bytes, int length, int writing,
                       int stream, ULONGLONG deadline) {
    int done = 0;
    while (done < length) {
        if (!DnsWaitSocket(s, writing, deadline)) return 0;
        int n = writing ? send(s, bytes + done, length - done, 0)
                        : recv(s, bytes + done, length - done, 0);
        if (n == SOCKET_ERROR && WSAGetLastError() == WSAEWOULDBLOCK) continue;
        if (n <= 0 || (!stream && n != length)) return 0;
        done += n;
    }
    return DnsProbeActive(deadline);
}

static int DnsProbeSocket(const char *ip, int family, int timeoutMs, int *outMs, int tcp) {
    if (!ip || !outMs || timeoutMs <= 0 || (family != 4 && family != 6)) return 0;
    ULONGLONG deadline = GetTickCount64() + (ULONGLONG)timeoutMs;
    struct sockaddr_storage address;
    ZeroMemory(&address, sizeof(address));
    int size;
    if (family == 6) {
        struct sockaddr_in6 *a = (struct sockaddr_in6 *)&address;
        a->sin6_family = AF_INET6; a->sin6_port = htons(53);
        if (inet_pton(AF_INET6, ip, &a->sin6_addr) != 1) return 0;
        size = sizeof(*a);
    } else {
        struct sockaddr_in *a = (struct sockaddr_in *)&address;
        a->sin_family = AF_INET; a->sin_port = htons(53);
        if (inet_pton(AF_INET, ip, &a->sin_addr) != 1) return 0;
        size = sizeof(*a);
    }
    SOCKET s = socket(family == 6 ? AF_INET6 : AF_INET, tcp ? SOCK_STREAM : SOCK_DGRAM,
                       tcp ? IPPROTO_TCP : IPPROTO_UDP);
    if (s == INVALID_SOCKET) return 0;
    int ok = 0;
    u_long nonblocking = 1;
    if (ioctlsocket(s, FIONBIO, &nonblocking) != 0) goto done;
    /* Connecting UDP also pins replies to the selected numeric endpoint. */
    if (connect(s, (const struct sockaddr *)&address, size) != 0) {
        if (WSAGetLastError() != WSAEWOULDBLOCK || !DnsWaitSocket(s, 1, deadline)) goto done;
    }
    int error = 0, errorSize = sizeof(error);
    if (getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&error, &errorSize) != 0 ||
        errorSize != sizeof(error) || error != 0) goto done;
    BYTE query[66];
    WORD id = (WORD)((GetTickCount() ^ (size_t)ip) & 0xFFFF);
    int qlen = BuildQuery(query + (tcp ? 2 : 0), id);
    if (tcp) { query[0] = (BYTE)(qlen >> 8); query[1] = (BYTE)qlen; }
    LARGE_INTEGER t0, t1, frequency;
    if (!QueryPerformanceFrequency(&frequency) || frequency.QuadPart <= 0 ||
        !QueryPerformanceCounter(&t0)) goto done;
    if (!DnsTransfer(s, (char *)query, qlen + (tcp ? 2 : 0), 1, tcp, deadline)) goto done;
    char reply[512];
    int received = 0;
    if (tcp) {
        BYTE length[2];
        if (!DnsTransfer(s, (char *)length, 2, 0, 1, deadline)) goto done;
        received = ((int)length[0] << 8) | length[1];
        if (received < 12 || received > (int)sizeof(reply) ||
            !DnsTransfer(s, reply, received, 0, 1, deadline)) goto done;
    } else {
        for (;;) {
            if (!DnsWaitSocket(s, 0, deadline)) goto done;
            received = recv(s, reply, sizeof(reply), 0);
            if (received == SOCKET_ERROR && WSAGetLastError() == WSAEWOULDBLOCK) continue;
            break;
        }
        if (received < 12) goto done;
    }
    if (!DnsProbeActive(deadline) || !QueryPerformanceCounter(&t1) ||
        t1.QuadPart < t0.QuadPart ||
        (WORD)(((BYTE)reply[0] << 8) | (BYTE)reply[1]) != id ||
        ((BYTE)reply[2] & 0x80) == 0) goto done;
    *outMs = (int)((t1.QuadPart - t0.QuadPart) * 1000 / frequency.QuadPart);
    ok = 1;
done:
    closesocket(s);
    return ok;
}

static int DnsProbe(const char *ip, int family, int timeoutMs, int *outMs) {
    return DnsProbeSocket(ip, family, timeoutMs, outMs, 0);
}
static int DnsProbeTcp(const char *ip, int family, int timeoutMs, int *outMs) {
    return DnsProbeSocket(ip, family, timeoutMs, outMs, 1);
}

static int Median3(int *a) {
    int x = a[0], y = a[1], z = a[2], t;
    if (x > y) { t = x; x = y; y = t; }
    if (y > z) { t = y; y = z; z = t; }
    if (x > y) { t = x; x = y; y = t; }
    return y;
}

static void BuildRows(void) {
    g_rowCount = 0;
    for (int i = 0; i < SERVER_COUNT; i++) {
        const DnsServer *s = &SERVERS[i];
        const char *ips4[2] = { s->v4a, s->v4b };
        const char *ips6[2] = { s->v6a, s->v6b };
        for (int b = 0; b < 2; b++) {
            if (ips4[b] && ips4[b][0]) {
                Row *r = &g_rows[g_rowCount++];
                ZeroMemory(r, sizeof(*r));
                r->srv = i; r->family = 4; r->ip = ips4[b]; r->isBackup = b;
            }
            if (ips6[b] && ips6[b][0]) {
                Row *r = &g_rows[g_rowCount++];
                ZeroMemory(r, sizeof(*r));
                r->srv = i; r->family = 6; r->ip = ips6[b]; r->isBackup = b;
            }
        }
    }
}
