# `kill()`

## Purpose
Send a signal to a process or process group. In these labs it appears almost exclusively inside the `ERR` macro to tear down the whole process group on a fatal, "this should be impossible" error.

## Prototype
```c
int kill(pid_t pid, int sig);
```

## Common Arguments In These Labs
- `pid == 0`: deliver `sig` to **every** process in the caller's process group - the forked children share the parent's group, so one call reaches all of them.
- `sig == SIGKILL`: uncatchable, immediate termination - no child can ignore or trap it.

## Returns
- `0` on success, `-1` on error. The return value is unused: `kill(0, SIGKILL)` sits inside the comma expression of `ERR`, right before `exit`.

## Used In These Labs
- The `ERR` macro is defined identically in all three programs:
  ```c
  #define ERR(source) (fprintf(stderr, "%s:%d\n", __FILE__, __LINE__), \
                        perror(source), kill(0, SIGKILL), exit(EXIT_FAILURE))
  ```
  Any `ERR("pipe")`, `ERR("read")`, `ERR("close")`, `ERR("fork")`, etc. first logs file:line and `perror`, then `kill(0, SIGKILL)` wipes the entire group - server/teacher/dealer and every surviving child - so a fatal bug never leaves orphaned players blocked on a pipe.

## Example
```c
if (pipe(fd))
    ERR("pipe");   // logs, then kill(0, SIGKILL) tears down the whole group
```

## Common Mistakes / When NOT To Use
- Using `ERR` (hence `kill(0, SIGKILL)`) on a **soft** error like `EPIPE`: a single dropped peer should be handled with `drop_player` / `break`, not by killing everyone.
- Forgetting that `pid == 0` targets the *whole group*: if the parent were in a different group than expected, the blast radius changes.
- `SIGKILL` cannot be caught - children get no chance to flush or clean up; that is acceptable only because `ERR` is the unrecoverable path.

## Related
- [exit](./exit.md)
- [wait](./wait.md)
- [write](./write.md)
