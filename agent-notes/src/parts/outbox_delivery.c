/* ---------------- immutable outbox -> durable per-note receipt ----------------
   Worker-only disk/network operations. Never consult or mutate the UI's short
   history, link, status or preferences; none of those is a deletion proof. */
static void FlushOutbox(StatusPollResult *job) {
    wchar_t pattern[NOTES_PATH_CAP];
    WIN32_FIND_DATAW fd;
    if (!NotesPath(pattern, NOTES_PATH_CAP, job->outboxDir, L"*.txt")) return;
    HANDLE search = FindFirstFileW(pattern, &fd);
    if (search == INVALID_HANDLE_VALUE) return;
    int attempted = 0;
    do {
        if (NotesWorkStopped(job) || attempted >= NOTES_BATCH_MAX) { job->moreQueued = 1; break; }
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        wchar_t path[NOTES_PATH_CAP], proofPath[NOTES_PATH_CAP], receipt[NOTES_ID_CAP];
        if (!NotesNameValid(fd.cFileName) ||
            !NotesPath(path, NOTES_PATH_CAP, job->outboxDir, fd.cFileName) ||
            !NotesPath(proofPath, NOTES_PATH_CAP, job->receiptDir, fd.cFileName)) {
            job->localFailed++;
            continue;
        }
        if (NotesReceiptLoad(job->receiptDir, fd.cFileName, receipt)) {
            /* Crash after receipt publication, or a previously failed delete:
               finish cleanup without reposting to this OR a new receiver. */
            attempted++;
            if (DeleteFileW(path)) job->sent++;
            else job->localFailed++;
            continue;
        }
        if (FileExistsW(proofPath)) {
            /* Preserve an unreadable/corrupt proof and the original note. */
            job->localFailed++;
            continue;
        }
        if (!job->link[0] || GetTickCount64() < job->retryNotBefore) {
            job->moreQueued = 1;
            continue;
        }
        DWORD length = 0;
        char *body = NotesReadAll(path, NOTES_MAX_BYTES, &length);
        int hasText = 0;
        if (body) for (DWORD i = 0; i < length; i++)
            if ((unsigned char)body[i] > 0x20 && (unsigned char)body[i] != 0x7f) { hasText = 1; break; }
        if (!body || !length || !hasText || memchr(body, '\0', length) ||
            MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, body, (int)length, NULL, 0) <= 0) {
            /* No truncation, partial read, invalid UTF-8, empty send or silent
               deletion of an older file that exceeds the receiver limit. */
            free(body);
            job->localFailed++;
            continue;
        }
        wchar_t noteKey[80];
        wcscpy(noteKey, fd.cFileName);
        noteKey[wcslen(noteKey) - 4] = L'\0';
        char receipt8[NOTES_ID_CAP];
        attempted++;
        int posted = HttpPostNote(job->link, L"/note", noteKey, body, (int)length,
                                   receipt8, sizeof(receipt8), job);
        free(body);
        if (!posted) {
            job->receiverIssue = job->requestIssue;
            if (job->postCode == 400 || job->postCode == 413) { job->localFailed++; continue; }
            job->networkFailed++;
            break;  /* one unavailable receiver must not cost N timeouts */
        }
        if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, receipt8, -1,
                                receipt, NOTES_ID_CAP) > 0 &&
            NotesReceiptStore(job->receiptDir, fd.cFileName, receipt) && DeleteFileW(path)) {
            job->sent++;
        } else {
            /* Receipt publication precedes source removal. Any failed local
               write/flush/rename/delete keeps a retry-safe durable owner. */
            job->localFailed++;
        }
    } while (FindNextFileW(search, &fd));
    FindClose(search);
}
