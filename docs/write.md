# `write()`

## Purpose
Push a fixed-size frame into a pipe. When the read end is gone, `write` fails with `EPIPE` (and would raise `SIGPIPE`, which these labs ignore) - the signal a peer has dropped.

## Prototype
```c
ssize_t write(int fd, const void *buf, size_t count);
```

## Common Arguments In These Labs
- `fd`: a pipe **write** end (`fd[1]`).
- `buf`/`count`: one whole fixed-size message. Because `count <= PIPE_BUF`, the write is atomic - it never interleaves with another writer on a shared pipe.

## Returns
- `count` on success (full frame written).
- `-1` with `errno == EPIPE` when no reader remains. Because `SIGPIPE` is ignored (`sethandler(SIG_IGN, SIGPIPE)`), the process survives and inspects `errno` instead of dying.
- `-1` on any other error -> fatal `ERR("write")`.

## Used In These Labs
- `website_lab_2/sop.c::send_msg` builds a zero-padded 16-byte frame, writes it, and **returns -1 on `EPIPE`** (not fatal) so `server_work` can `drop_player`. `player_work` calls it and `break`s when the server is gone.
- `website_lab_3/sop.c`: students write attempts to the shared `R`; `EPIPE` there means the teacher left -> "I need more time". The teacher in `teach` writes verdicts to `to[i]`; an `EPIPE` (student already timed out) is swallowed with `continue`, not treated as fatal.
- `website_lab_4/sop.c`: `player_work` writes `bet_msg` to the shared `bet_w`, breaking on `EPIPE` (dealer gone); `player_leave` writes the `LEAVE` sentinel, tolerating `EPIPE`. `dealer_work` writes the lucky number to each `res_w[i]`, dropping the player on `EPIPE`.

## Example
```c
ssize_t c = TEMP_FAILURE_RETRY(write(fd, buf, MSG_SIZE));
if (c < 0) {
    if (errno == EPIPE)
        return -1;     // reader gone: soft error, drop the peer
    ERR("write");
}
```

## Common Mistakes / When NOT To Use
- Forgetting to ignore `SIGPIPE`: the first broken write kills the whole process instead of returning `EPIPE`.
- Calling `ERR` on `EPIPE`: a dropped peer is a *soft* error here; tear-down should drop one link, not `kill(0, ...)` the group.
- Writing frames larger than `PIPE_BUF` to a shared pipe: writes may interleave and readers get garbage.

## Related
- [read](./read.md)
- [close](./close.md)
- [pipe](./pipe.md)
