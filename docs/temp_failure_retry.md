# `TEMP_FAILURE_RETRY()`

## Purpose
Guard macro that restarts a syscall when it is interrupted by a signal (`errno == EINTR`). Since every lab installs a `SIGCHLD` handler (and lab3 adds `SIGALRM`), any blocking `read`/`write`/`close`/`nanosleep` can return early with `EINTR`; this macro re-runs it until it makes real progress.

## Definition
The verbatim definition shared by all three labs (guarded so it never clashes with the glibc one):
```c
#ifndef TEMP_FAILURE_RETRY
#define TEMP_FAILURE_RETRY(expression) \
    (__extension__({ \
        long int __result; \
        do \
            __result = (long int)(expression); \
        while (__result == -1L && errno == EINTR); \
        __result; \
    }))
#endif
```

## How It Works
The statement-expression evaluates `expression`, and loops while the result is `-1` and `errno == EINTR`. The final `__result` becomes the value of the macro, so it is a drop-in wrapper: `ssize_t c = TEMP_FAILURE_RETRY(read(fd, buf, n));`.

## Used In These Labs
- `website_lab_2/sop.c`: wraps every `close`, the `write` in `send_msg`, and the `read` in `recv_msg`.
- `website_lab_4/sop.c`: wraps the player's bet `write`/result `read` and the dealer's `read`/`write`.
- `website_lab_3/sop.c`: wraps attendance and verdict I/O, all `close`s, and `student_work`'s reads.

## The One Deliberate Omission
`website_lab_3/sop.c::teach` reads the shared upstream pipe **without** the macro:
```c
// deliberately NOT TEMP_FAILURE_RETRY: SIGALRM must interrupt this read
ssize_t c = read(R, msg, MSG_SIZE);
if (c < 0) {
    if (errno == EINTR) {
        if (time_is_up) break;   // alarm fired -> lab is over
        continue;                // some other signal -> retry by hand
    }
    ERR("teacher read attempt");
}
```
Here `EINTR` is the whole point: `alarm(2)` raises `SIGALRM`, the handler sets `time_is_up`, and the bare `read` lets the teacher notice and stop grading. Wrapping it would swallow the alarm and block forever. Note `ms_sleep` has its own hand-written EINTR loop for the same reason it must not be silently restarted by the macro semantics.

## Common Mistakes
- Wrapping the alarm/SIGINT-interruptible read (as above) — defeats the timeout.
- Using it where you must distinguish a partial result: it only restarts on `EINTR`, it does **not** loop on short reads/writes (the labs rely on fixed-size frames << `PIPE_BUF` instead).

## Related
- [err](./err.md)
- [ms_sleep](./ms_sleep.md)
- [message_framing](./message_framing.md)
