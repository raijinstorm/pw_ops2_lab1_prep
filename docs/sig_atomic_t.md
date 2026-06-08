# `volatile sig_atomic_t` flags

## Purpose
The safe channel between a signal handler and your main code. A handler may run at any instant, so it can do almost nothing safely — but it *can* set a single `volatile sig_atomic_t` flag that the main loop later checks.

## Definition / Declaration
```c
volatile sig_atomic_t time_is_up = 0;

void sigalrm_handler(int sig) { time_is_up = 1; }
```

## Why `volatile` And `sig_atomic_t`
- `sig_atomic_t`: an integer type the standard guarantees can be read/written in one indivisible step, so the main code never observes a half-updated value.
- `volatile`: forbids the compiler from caching the flag in a register or optimizing away the re-read. Without it, a loop like `while (!time_is_up)` could be hoisted into an infinite loop because the compiler cannot see the asynchronous write.
- Together they make the flag the only thing a handler should touch. Calling `printf`, `malloc`, etc. from a handler is undefined (not async-signal-safe); flipping a flag is fine.

## Used In These Labs
- `website_lab_3/sop.c` declares `volatile sig_atomic_t time_is_up = 0;`. `sigalrm_handler` sets it; that is the handler's entire body.
- The grading loop in `teach` checks it after an interrupted `read`:
  ```c
  if (errno == EINTR) {
      if (time_is_up)
          break;     // alarm fired -> end the lab
      continue;
  }
  ```
- `main` checks it again to decide whether to print `Teacher: END OF TIME!` and the scoreboard.

Labs 2 and 4 have no such flag — they react to pipe EOF/`EPIPE` directly and need no async event flag.

## Example
```c
volatile sig_atomic_t quit = 0;
void on_sig(int s) { quit = 1; }
/* ... */
while (!quit) {
    /* a blocking syscall here returns EINTR when the signal arrives;
       check quit, then break or continue */
}
```

## Common Mistakes / When NOT To Use
- Dropping `volatile` — the optimizer may never re-read the flag.
- Using a plain `int` or a `struct`/`long long` you assume is atomic; only `sig_atomic_t` is guaranteed atomic against signal delivery.
- Doing real work in the handler (printing, freeing) instead of just setting the flag.
- The flag only helps if a blocking call can be interrupted: no `SA_RESTART`, and the call is *not* wrapped in `TEMP_FAILURE_RETRY` (see [alarm](./alarm.md)).

## Related
- [alarm](./alarm.md)
- [sigaction](./sigaction.md)
- [sethandler](./sethandler.md)
