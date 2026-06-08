# `sigchld_handler()` (the SIGCHLD reaper)

## Purpose
A `SIGCHLD` handler that reaps every child that has already exited, in a non-blocking loop, so the parent never accumulates zombies while it is busy in its main loop.

## Definition
```c
void sigchld_handler(int sig) {
    pid_t pid;
    for (;;) {
        pid = waitpid(0, NULL, WNOHANG);
        if (0 == pid)
            return;                 // no more *ready* children right now
        if (0 >= pid) {
            if (ECHILD == errno)
                return;             // no children left at all
            ERR("waitpid:");
        }
    }
}
```

## Why The Loop
Signals coalesce: several children dying at once may deliver a single `SIGCHLD`. A handler that reaps only one child would leak the rest as zombies. The loop drains all ready children. `WNOHANG` makes `waitpid` return `0` instead of blocking once none are ready, which ends the loop — a signal handler must not block.

## Used In These Labs
The identical handler appears in all three programs and is installed via `sethandler(sigchld_handler, SIGCHLD)`:
- `website_lab_2/sop.c::sigchld_handler` reaps players that exit early (5% mid-round failure) and at game end.
- `website_lab_3/sop.c::sigchld_handler` reaps students that finish or run out of time.
- `website_lab_4/sop.c::sigchld_handler` reaps players that go broke or cash out.

Each `main` still does a final `while (wait(NULL) > 0);` after the work loop to collect any stragglers the handler did not happen to catch.

## Example
```c
if (sethandler(sigchld_handler, SIGCHLD))
    ERR("Setting SIGCHLD handler");
/* ... fork children, run the parent loop ... */
while (wait(NULL) > 0)
    ;
if (errno != ECHILD)
    ERR("wait");
```

## Common Mistakes / When NOT To Use
- Calling `wait` once (no loop, no `WNOHANG`) — leaks zombies and can block inside the handler.
- Using `0 >= pid` to check failure (as the labs do) is fine because pid `0` is handled first; but treat `-1` with `errno == ECHILD` as "done", not as an error.
- Note `ERR` calls non-async-signal-safe functions; acceptable here only because it is a fatal "impossible" path.

## Related
- [sethandler](./sethandler.md)
- [sigaction](./sigaction.md)
