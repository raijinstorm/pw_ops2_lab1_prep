# `ERR()`

## Purpose
Lab macro for fatal "this should be impossible" failures. It prints the source location, a `perror`, then **kills the whole process group** and exits. The `kill(0, SIGKILL)` is the fork-aware twist: one dead syscall takes down the server and every child it forked, so no orphan keeps running.

## Definition
```c
#define ERR(source) (fprintf(stderr, "%s:%d\n", __FILE__, __LINE__), perror(source), kill(0, SIGKILL), exit(EXIT_FAILURE))
```

## When To Use
Wrap any syscall whose `-1` means the program is broken, not just a peer leaving:
- `pipe`, `fork`, `malloc`/`calloc`, `sigaction` setup, `alarm`.
- `close` (a failing `close` is a bug, never a soft condition).
- `read`/`write` errors that are **not** the expected EOF/`EPIPE`.

## Used In These Labs
- `website_lab_2/sop.c::create_players` wraps `pipe` and `fork`; `send_msg`/`recv_msg` use `ERR("write")`/`ERR("read")` only after they have already handled `EPIPE`/EOF.
- `website_lab_3/sop.c::teach` calls `ERR("teacher read attempt")` for a real read error but `continue`s on `EINTR` and `break`s on EOF.
- `website_lab_4/sop.c::dealer_work` uses `ERR("dealer read bet")` and `ERR("dealer short read")`, but treats a 0-byte read and `EPIPE` as soft (a player merely left).

## When NOT To Use
A peer leaving is **not** an error in these labs. A broken pipe (`write` -> `EPIPE`), an EOF (`read` -> 0), or a missing child is the normal "player/student dropped" path: print a message, drop that one peer, and keep the game going. Calling `ERR` there would `SIGKILL` everyone over a single quitter.

## Related
- [temp_failure_retry](./temp_failure_retry.md)
- [drop_peer](./drop_peer.md)
- [sethandler](./sethandler.md)
