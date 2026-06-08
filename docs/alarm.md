# `alarm()` and `SIGALRM`

## Purpose
Arm a one-shot, process-wide timer. After `seconds` real seconds the kernel delivers `SIGALRM`. Lab3 uses it as the lab time limit: when it fires, the blocking grading `read` is interrupted and the teacher stops.

## Prototype
```c
unsigned int alarm(unsigned int seconds);
```

## Common Arguments In These Labs
- `seconds`: `ALARM_SECONDS` (2). Armed in `website_lab_3/sop.c::main` right after attendance, immediately before the grading loop:
  ```c
  alarm(ALARM_SECONDS);  // start the lab clock
  teach(n, to, pids, R[0], points);
  ```

## Returns
- The number of seconds left on any previously set alarm (`0` if none). Never an error.

## How It Wires Up
1. `sethandler(sigalrm_handler, SIGALRM)` installs the handler in `main`.
2. `sigalrm_handler` does one thing: `time_is_up = 1;` (a `volatile sig_atomic_t` flag — see [sig_atomic_t](./sig_atomic_t.md)).
3. The grading `read` in `teach` is **deliberately NOT wrapped in `TEMP_FAILURE_RETRY`** so that `SIGALRM` can interrupt it:
   ```c
   // deliberately NOT TEMP_FAILURE_RETRY: SIGALRM must interrupt this read
   ssize_t c = read(R, msg, MSG_SIZE);
   if (c < 0) {
       if (errno == EINTR) {
           if (time_is_up)
               break;      // END OF TIME path
           continue;       // some other signal, retry the read
       }
       ERR("teacher read attempt");
   }
   ```
   Because `sethandler` sets `sa_flags = 0` (no `SA_RESTART`), the interrupted `read` returns `-1`/`EINTR` instead of restarting.

## The END OF TIME Path
On break, `main` sees `time_is_up`, prints `Teacher: END OF TIME!` and the score table, then closes every individual pipe (`to[i]`). That close makes any student still blocked in `read` see EOF and quit ("I need more time").

## Common Mistakes / When NOT To Use
- Wrapping that one `read` in `TEMP_FAILURE_RETRY` defeats the timer — the read would silently restart and the lab would never end.
- `EINTR` does not always mean the alarm: the code re-checks `time_is_up` and otherwise `continue`s.
- `alarm` is one-shot; it is not re-armed here because the timer only needs to fire once.

## Related
- [sig_atomic_t](./sig_atomic_t.md)
- [sethandler](./sethandler.md)
- [sigaction](./sigaction.md)
