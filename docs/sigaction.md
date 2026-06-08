# `sigaction()`

## Purpose
Install (or query) the disposition of a signal. The portable, race-free replacement for `signal()` — it lets you set a handler or `SIG_IGN` with well-defined semantics.

## Prototype
```c
int sigaction(int signum, const struct sigaction *act, struct sigaction *oldact);
```

## Common Arguments In These Labs
- `signum`: `SIGCHLD`, `SIGPIPE`, and (lab3 only) `SIGALRM`.
- `act->sa_handler`: either a function `void f(int)` or `SIG_IGN`.
- `act->sa_mask`: zeroed via `memset` (no extra signals blocked during the handler).
- `act->sa_flags`: left `0`. Note this means **no `SA_RESTART`**, so syscalls return `EINTR` — which is exactly what lab3 relies on to break its grading `read` on `SIGALRM`.
- `oldact`: always `NULL` in these labs (we never restore a previous disposition).

## Returns
- `0` on success.
- `-1` and sets `errno` (e.g. `EINVAL` for an uncatchable signal). All labs wrap the `-1` via the `sethandler` helper, which returns `-1` to the caller and triggers `ERR`.

## Used In These Labs
Never called directly — every lab funnels signal setup through the `sethandler` wrapper (see [sethandler](./sethandler.md)). For instance `website_lab_3/sop.c::main` installs three dispositions in a row: `SIG_IGN` for `SIGPIPE`, `sigchld_handler` for `SIGCHLD`, and `sigalrm_handler` for `SIGALRM`. `website_lab_2` and `website_lab_4` install the first two only.

## Example
```c
struct sigaction act;
memset(&act, 0, sizeof(act));
act.sa_handler = sigchld_handler;
if (sigaction(SIGCHLD, &act, NULL) == -1)
    ERR("sigaction");
```

## Common Mistakes / When NOT To Use
- Prefer this over `signal()`: `signal()` has platform-dependent restart and reset behavior.
- Forgetting `memset(&act, 0, ...)` leaves `sa_mask`/`sa_flags` uninitialized — undefined blocking and flags.
- Do not add `SA_RESTART` if you depend on `EINTR` to wake a blocking `read` (lab3's alarm path).

## Related
- [sethandler](./sethandler.md)
- [sigchld_handler](./sigchld_handler.md)
- [sig_atomic_t](./sig_atomic_t.md)
