# `sethandler()`

## Purpose
Lab helper that wraps `sigaction()` so a handler (or `SIG_IGN`) can be installed in one line. Returns `-1` on failure so the caller can `ERR`.

## Definition
```c
int sethandler(void (*f)(int), int sigNo) {
    struct sigaction act;
    memset(&act, 0, sizeof(struct sigaction));
    act.sa_handler = f;
    if (-1 == sigaction(sigNo, &act, NULL))
        return -1;
    return 0;
}
```

## Common Arguments In These Labs
- `f`: a handler function `void f(int)` (e.g. `sigchld_handler`, `sigalrm_handler`) or the constant `SIG_IGN`.
- `sigNo`: `SIGCHLD`, `SIGPIPE`, or `SIGALRM`.

## Returns
- `0` on success.
- `-1` if the underlying `sigaction` failed (errno set). Callers wrap it: `if (sethandler(...)) ERR("...")`.

## Used In These Labs
All three labs define this identical helper and call it from `main`:
- `website_lab_2/sop.c::main` — `SIG_IGN` for `SIGPIPE`, `sigchld_handler` for `SIGCHLD`.
- `website_lab_3/sop.c::main` — same two, plus `sigalrm_handler` for `SIGALRM` (the lab time limit).
- `website_lab_4/sop.c::main` — `SIG_IGN` for `SIGPIPE`, `sigchld_handler` for `SIGCHLD`.

`SIGPIPE` is ignored so that writing to a closed pipe yields `EPIPE` on the `write` instead of killing the process — the code then drops the dead peer rather than dying.

## Example
```c
if (sethandler(SIG_IGN, SIGPIPE))
    ERR("Setting SIGPIPE handler");
if (sethandler(sigchld_handler, SIGCHLD))
    ERR("Setting SIGCHLD handler");
```

## Common Mistakes / When NOT To Use
- The `memset` is mandatory; dropping it leaves `sa_mask`/`sa_flags` garbage.
- It zeroes `sa_flags`, so there is no `SA_RESTART` — handlers interrupt blocking syscalls with `EINTR`. That is wanted for the lab3 alarm `read`, but elsewhere syscalls must be wrapped in `TEMP_FAILURE_RETRY`.

## Related
- [sigaction](./sigaction.md)
- [sigchld_handler](./sigchld_handler.md)
- [alarm](./alarm.md)
