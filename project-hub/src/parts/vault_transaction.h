#ifndef HUB_VAULT_TRANSACTION_H
#define HUB_VAULT_TRANSACTION_H
/* Production transaction coordinator, exercised with synthetic I/O as well as
   native adapters. A compare is an optimistic conflict guard, NOT a file lock.
   Durable originals are saved before entering here. Crash recovery is manual;
   a multi-file restore is not claimed to be filesystem-atomic. */
typedef int (*HvCompareFn)(void *ctx, int file, int updated);
typedef int (*HvWriteFn)(void *ctx, int file, int updated);
enum { HV_APPLIED = 1, HV_CONFLICT = 0, HV_IO = -1, HV_PARTIAL = -2 };
static int HvCommit(void *ctx, int count, HvCompareFn same, HvWriteFn write) {
    for (int i = 0; i < count; i++) if (!same(ctx, i, 0)) return HV_CONFLICT;
    int completed = 0, reason = HV_IO;
    for (; completed < count; completed++) {
        if (!same(ctx, completed, 0)) { reason = HV_CONFLICT; break; }
        if (!write(ctx, completed, 1)) break;
    }
    if (completed == count) return HV_APPLIED;
    int rollbackOk = 1;
    while (completed > 0) {
        completed--;
        /* Never undo an intervening edit by another app/user. */
        if (!same(ctx, completed, 1) || !write(ctx, completed, 0)) rollbackOk = 0;
    }
    return rollbackOk ? reason : HV_PARTIAL;
}
#endif
