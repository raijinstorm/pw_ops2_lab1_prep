# `fork()`

## Purpose
Spawn a child process that inherits the parent's open file descriptors - the mechanism that turns one server into N players/students.

## Prototype
```c
pid_t fork(void);
```

## Returns
- `0` in the child.
- The child's PID in the parent.
- `-1` on error, `errno` set -> `ERR("fork")`.

## Used In These Labs
- `website_lab_2/sop.c::create_players` forks inside the loop; `case 0:` runs `player_work` then `free(s2p); free(p2s); exit(EXIT_SUCCESS)`. Pipes are created *before* the fork so the child inherits every end made so far.
- `website_lab_3/sop.c::create_students` forks per student; the child closes the write ends `to[j]` of all previously-made individual pipes plus the read end it does not own, then runs `student_work(tmpfd[0], R)`. Parent keeps `to[i] = tmpfd[1]`.
- `website_lab_4/sop.c::create_players` forks per player; the child closes the dealer's `bet_r`, closes every other player's result write end, then runs `player_work(money, bet_w, tmpfd[0])`. Dealer keeps only `res_w[i] = tmpfd[1]`.

## fd inheritance: who keeps what
After `fork()` both processes hold every inherited end. Each must immediately close the ends it will not use, or EOF never propagates and pipes leak. The child keeps the ends for *its* direction; the parent keeps the matching opposite ends for *that* child only.

## Example
```c
if (pipe(fd))
    ERR("pipe");
switch (fork()) {
    case 0:
        child_work(fd[0]);
        exit(EXIT_SUCCESS);
    case -1:
        ERR("fork");
}
if (TEMP_FAILURE_RETRY(close(fd[0])))   // parent drops the read end
    ERR("close");
```

## Common Mistakes / When NOT To Use
- Not closing inherited sibling ends in the child: a later player still holds a write end of an earlier pipe, so the earlier reader never sees EOF.
- Forgetting `exit()` after the child's work function returns - the child would fall through into the parent's loop and fork again.
- Forking without a `SIGCHLD` handler (or final `wait` loop): children become zombies.

## Related
- [pipe](./pipe.md)
- [close](./close.md)
- [exit](./exit.md)
- [wait](./wait.md)
