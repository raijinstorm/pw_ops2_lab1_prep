# `exit()`

## Purpose
Terminate the current process with a status, after freeing buffers and closing fds so children leave no leaks and sanitizers (ASan/LSan) stay clean.

## Prototype
```c
void exit(int status);
```

## Common Arguments In These Labs
- `EXIT_SUCCESS`: normal child/parent completion.
- `EXIT_FAILURE`: bad `argv` (`usage`) and the final clause of the `ERR` macro.

## Returns
- Does not return. Runs `atexit` handlers and flushes stdio, then ends the process.

## Used In These Labs
- **Child termination.** In `website_lab_2/sop.c::create_players` the child runs `player_work`, then `free(s2p); free(p2s); exit(EXIT_SUCCESS)` - the child frees the inherited arrays before exiting. `player_work` itself, on the 5% mid-round failure, frees `used`, closes `rfd`/`wfd`, then `exit(EXIT_SUCCESS)`.
- **lab3 student.** `create_students`' child closes `tmpfd[0]` and `R` after `student_work` returns, then `exit(EXIT_SUCCESS)`. `student_work` `return`s on a timeout (out of time) and the cleanup runs in the caller.
- **lab4 player.** `player_leave` writes the `LEAVE` sentinel, closes `bet_w` and `res_r`, then `exit(EXIT_SUCCESS)`; the normal `player_work` path closes both ends and returns to `create_players`, which calls `exit(EXIT_SUCCESS)`.
- **Parent.** Each `main` frees its `malloc`'d arrays, closes leftover ends, drains children with `wait`, and `return EXIT_SUCCESS` (an implicit `exit`).
- **Fatal path.** `exit(EXIT_FAILURE)` is the last term of `ERR`, after `kill(0, SIGKILL)`, and the body of `usage`.

## Example
```c
free(used);
if (TEMP_FAILURE_RETRY(close(rfd)) < 0)
    ERR("close");
if (TEMP_FAILURE_RETRY(close(wfd)) < 0)
    ERR("close");
exit(EXIT_SUCCESS);
```

## Common Mistakes / When NOT To Use
- Letting a child's work function fall through *without* `exit()`: the child re-enters the parent's fork loop and spawns more processes.
- Calling `exit()` before closing/freeing: leaks the inherited fds and buffers a child still holds, and EOF for peers may be delayed.
- Confusing `exit()` (process-wide, flushes stdio) with `_exit()` (no flush) - these labs want the flush.

## Related
- [fork](./fork.md)
- [close](./close.md)
- [kill](./kill.md)
- [wait](./wait.md)
