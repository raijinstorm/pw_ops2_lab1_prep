# `wait()` / `waitpid()`

## Purpose
Reap terminated children so they do not linger as zombies. Used both asynchronously in the `SIGCHLD` handler and synchronously in the final drain loop.

## Prototype
```c
pid_t wait(int *wstatus);
pid_t waitpid(pid_t pid, int *wstatus, int options);
```

## Common Arguments In These Labs
- `wait(NULL)`: status ignored; the parent only needs to collect each child.
- `waitpid(0, NULL, WNOHANG)`: reap any child in the caller's process group **without blocking** - returns `0` when none are ready, used inside a signal handler.

## Returns
- `> 0`: PID of a reaped child.
- `0`: (`WNOHANG` only) children exist but none have exited yet.
- `-1` with `errno == ECHILD`: no children left - the loop's exit condition.

## Used In These Labs
- **Async reaping.** `sigchld_handler` (identical in all three labs) loops `waitpid(0, NULL, WNOHANG)`, returning on `0` (none ready) or on `ECHILD` (all gone), else `ERR`. Installed via `sethandler(sigchld_handler, SIGCHLD)`.
- **Final drain.** `main` in lab2 and lab3 runs `while (wait(NULL) > 0);` then checks `if (errno != ECHILD) ERR("wait")` - the handler may have grabbed some children already, so the loop ends cleanly on `ECHILD`. Lab4's `main` runs the same `while (wait(NULL) > 0);` after `dealer_work`.

## Example
```c
void sigchld_handler(int sig) {
    pid_t pid;
    for (;;) {
        pid = waitpid(0, NULL, WNOHANG);
        if (0 == pid)
            return;
        if (0 >= pid) {
            if (ECHILD == errno)
                return;
            ERR("waitpid:");
        }
    }
}
```

## Common Mistakes / When NOT To Use
- Blocking `wait()` inside a `SIGCHLD` handler - use `WNOHANG` and a loop so one delivered signal reaps every pending child.
- Treating `ECHILD` as a failure: it is the normal "nothing left to reap" terminator for the drain loop.
- Relying only on the handler: signals coalesce, so the final `while (wait...)` loop still matters.

## Related
- [fork](./fork.md)
- [exit](./exit.md)
- [kill](./kill.md)
