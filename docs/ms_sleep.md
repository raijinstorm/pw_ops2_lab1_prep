# `ms_sleep()`

## Purpose
Lab helper that sleeps for a given number of **milliseconds**, restarting itself if a signal cuts the sleep short. It wraps `nanosleep`, which (unlike `sleep`) gives sub-second precision and reports the unslept remainder.

## Definition
From `website_lab_3/sop.c`:
```c
void ms_sleep(int ms) {
    struct timespec req = {ms / 1000, (long)(ms % 1000) * 1000000L};
    while (nanosleep(&req, &req) < 0 && errno == EINTR)
        ;
}
```

## How It Works
- The `timespec` is split into whole seconds (`ms / 1000`) and nanoseconds (`(ms % 1000) * 1e6`).
- `nanosleep(&req, &req)` writes the time **left** back into `req` when interrupted, so the `while` loop resumes the remaining nap instead of restarting the full duration — a hand-rolled `TEMP_FAILURE_RETRY` for sleeping.

## Used In These Labs
- `website_lab_3/sop.c::student_work` calls `ms_sleep(rand_range(MIN_WAIT_MS, MAX_WAIT_MS))` (`MIN_WAIT_MS = 100`, `MAX_WAIT_MS = 500`) before each attempt, so students take a random 100-500 ms to "work" on a stage. This staggers attempts on the shared upstream pipe and lets the `alarm(2)` deadline actually bite.

## Common Mistakes
- Using plain `sleep()` instead — it only takes whole seconds and cannot express 100-500 ms.
- Passing `nanosleep(&req, NULL)` for the remainder: on `EINTR` you would restart the whole interval, drifting longer than intended.
- A `tv_nsec` >= 1e9 is invalid; keeping the split as `ms / 1000` and `ms % 1000` avoids it.

## Related
- [temp_failure_retry](./temp_failure_retry.md)
