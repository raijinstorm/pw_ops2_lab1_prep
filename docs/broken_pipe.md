# The Breaking Rule (EOF, SIGPIPE, EPIPE)

## Purpose
A link "breaks" when one side is fully gone. The rule is asymmetric and is the natural stop/drop condition in every lab.

## The Rule
- When ALL writers (every open copy of the write end) are closed, the reader's `read` returns `0` — EOF.
- When the reader is gone, a `write` raises `SIGPIPE`. Default action kills the process. If `SIGPIPE` is ignored/blocked/handled, the `write` instead fails with `errno == EPIPE`.
- `EPIPE` is write-only. A read NEVER reports `EPIPE`, and a write never reports EOF (zero) for a non-zero request. Detect a dead peer on read via `0`, on write via `EPIPE`.

Every lab installs `sethandler(SIG_IGN, SIGPIPE)` in `main` so a broken link drops one peer instead of killing the coordinator.

## Used In These Labs
- `website_lab_2/sop.c`: `send_msg` returns `-1` when `write` gives `EPIPE`; the server's `server_work` calls `drop_player` (announce, close both server ends, mark inactive). When the server finishes all rounds it closes the remaining ends so active players see EOF in `recv_msg` (read==0) and exit. A failing player closes its ends, giving the server EOF on the next `recv_msg`.
- `website_lab_3/sop.c`: a student's `write` to the shared `R` returns `EPIPE` once the teacher has left -> "I need more time" and return. A student that reads `0` on its individual pipe learns the teacher closed it (time up). The teacher's grading `read(R, ...)` returns `0` only when every student is gone.
- `website_lab_4/sop.c`: `dealer_work` treats `read(bet_r) == 0` as "every writer vanished" and stops; a `write` to a result pipe failing with `EPIPE` means that player already left, so `drop_player` invalidates the slot. A player reading `0` from its result pipe, or getting `EPIPE` on its bet, breaks out and exits.

## Example
```c
ssize_t c = TEMP_FAILURE_RETRY(read(fd, buf, MSG_SIZE));
if (c < 0) ERR("read");
if (c == 0) { /* EOF: all writers gone -> stop or drop this peer */ }

if (TEMP_FAILURE_RETRY(write(fd, buf, MSG_SIZE)) < 0) {
    if (errno == EPIPE) { /* reader gone -> drop peer, do NOT ERR */ }
    else ERR("write");
}
```

## Common Mistakes
- Not ignoring `SIGPIPE`: the first write to a departed peer kills the whole program.
- Calling `ERR` on `EPIPE` — a broken link is a soft, expected condition here, not a fatal error.
- Forgetting to close a write end somewhere, so the reader never reaches EOF and hangs (see `closing_descriptors.md`).
- Expecting EOF on a write or `EPIPE` on a read — neither happens.

## Related
- [closing_descriptors](./closing_descriptors.md)
- [pipe_basics](./pipe_basics.md)
- [client_server_over_pipes](./client_server_over_pipes.md)
