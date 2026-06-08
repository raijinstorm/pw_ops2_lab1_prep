# Broken-Link Handling (`find_*` + `drop_*`)

## Purpose
In these labs a peer can vanish mid-game (a player crashes, cashes out, goes broke, or a student runs out of time). The parent must treat that as a **soft** event: identify which slot the gone peer occupies, close and invalidate its descriptor, decrement the active count, and keep the game running for everyone else. It must never `ERR` over a single quitter.

## The Pattern
- **Detect**: a `write` to the peer returns `-1` with `errno == EPIPE`, or a `read` returns `0` (EOF), or an expected reply does not arrive. (`SIGPIPE` is ignored at startup so `write` reports `EPIPE` instead of killing the process.)
- **Locate**: `find_*(pids, n, pid)` maps the sender pid carried in the frame to its array slot, returning `-1` if it is not tracked / already dropped.
- **Drop**: `drop_*` closes the peer's still-open end, marks the slot invalid (`active[i]=0` or `res_w[i]=-1`), and the caller decrements the live count. Subsequent rounds skip invalid slots.

## Used In These Labs
- `website_lab_2/sop.c` — 5% mid-round failure. `server_work` calls `drop_player(i, active, s2p, p2s)` whenever `send_msg` returns `-1` or `recv_msg` does not yield a `MSG_CARD`. `drop_player` guards on `active[idx]`, prints "Lost connection with player ...", sets `active[idx]=0`, and closes both server ends (`s2p[2*idx+1]`, `p2s[2*idx]`). Scoring then only counts `active[i]` players.
- `website_lab_4/sop.c` — broke / 10% cash-out / casino-always-wins. A leaving player sends an in-band `amount == LEAVE` frame; `dealer_work` uses `find_player(pids, n, msg.pid)` to get the slot and `drop_player(res_w, i)` to `close` and set `res_w[i] = -1`, then `active--`. An `EPIPE` on the result `write` triggers the same drop. When `read(bet_r)` returns `0` (every writer gone) the dealer drops all remaining slots and stops.
- `website_lab_3/sop.c` — symmetric, teacher side. The student side detects the **teacher** leaving: a `write` to the shared pipe returning `EPIPE`, or EOF on its individual pipe, both mean "out of time" and the student prints "I need more time" and returns. On the teacher side, `find_student(pids, n, pid)` maps a frame's pid to a slot, and a verdict `write` that hits `EPIPE` is simply `continue`d (that student already timed out).

## Example
```c
int find_player(pid_t *pids, int n, pid_t pid) {
    for (int i = 0; i < n; i++)
        if (pids[i] == pid)
            return i;
    return -1;
}

void drop_player(int *res_w, int i) {
    if (res_w[i] != -1) {            // idempotent: ignore an already-dropped slot
        if (TEMP_FAILURE_RETRY(close(res_w[i])))
            ERR("close");
        res_w[i] = -1;
    }
}
```

## Common Mistakes
- Calling `ERR` on `EPIPE`/EOF — that `SIGKILL`s the whole group over one quitter. These are expected, handle them inline.
- Not making the drop idempotent: a slot can be reported gone twice (failed `write` then failed `read`), so guard on the sentinel (`active[i]` / `res_w[i] != -1`) and never `close` a descriptor twice.
- Forgetting to decrement the active count, so the parent loops forever waiting for a peer that is gone.
- Leaving `SIGPIPE` at its default — a broken `write` would kill the parent before you ever see `EPIPE`. Install `sethandler(SIG_IGN, SIGPIPE)` first.

## Related
- [message_framing](./message_framing.md)
- [create_children](./create_children.md)
- [closing_descriptors](./closing_descriptors.md)
- [err](./err.md)
