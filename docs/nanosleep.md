# `nanosleep()`

## Purpose
Suspend the calling process for a high-resolution interval given as a `struct timespec`. In these labs it backs the `ms_sleep()` helper that makes a student "work" for a few hundred milliseconds between attempts.

## Prototype
```c
int nanosleep(const struct timespec *req, struct timespec *rem);
```

## Parameters / Common Arguments In These Labs
- `req`: requested sleep `{tv_sec, tv_nsec}`. `tv_nsec` must be in `[0, 999999999]`.
- `rem`: out-parameter; on `EINTR` it receives the **leftover** time so the sleep can be resumed.

## Returns
- `0` if the full interval elapsed.
- `-1` with `errno == EINTR` if a signal interrupted it (leftover written to `rem`); `EINVAL` for a bad `tv_nsec`.

## Used In These Labs
- `website_lab_3/sop.c::ms_sleep` converts a millisecond count into a `timespec` (`{ms/1000, (ms%1000)*1000000}`) and loops `while (nanosleep(&req, &req) < 0 && errno == EINTR)`. Passing the **same** struct as both `req` and `rem` is the idiom for resuming after an interrupt with the remaining time.
- Called from `student_work` via `ms_sleep(rand_range(MIN_WAIT_MS, MAX_WAIT_MS))` before each stage attempt, so students fire attempts at staggered, randomized moments.

## Example
```c
// sleep ms milliseconds, restarting on EINTR with the leftover time
void ms_sleep(int ms) {
    struct timespec req = {ms / 1000, (long)(ms % 1000) * 1000000L};
    while (nanosleep(&req, &req) < 0 && errno == EINTR)
        ;
}
```

## Common Mistakes / When NOT To Use
- Forgetting the `EINTR` loop: with `SIGCHLD`/`SIGALRM` handlers installed, an un-restarted `nanosleep` returns early and the "work" is shorter than intended.
- Do **not** wrap it in `TEMP_FAILURE_RETRY` blindly if you actually want a signal to cut the sleep short. Here we *do* want to finish the interval, so we restart with the leftover.
- `tv_nsec >= 1000000000` yields `EINVAL`; keep the modulo split correct.

## Related
- [rand_range](./rand_range.md)
- [srand_rand](./srand_rand.md)
