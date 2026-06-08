# Closing Unused Descriptors

## Purpose
After `fork()`, every pipe end the parent had open is duplicated in the child. Each process must close every end it does not use. Skip one and the reader never sees EOF (it hangs forever), plus you leak descriptors.

## Why EOF Depends On It
EOF arrives only when ALL copies of a write end are closed (see `broken_pipe.md`). If a child keeps a write end it should not — or the parent forgets to close its copy — that pipe still has a live writer, so the reader blocks indefinitely. The discipline is mechanical: keep exactly the one end this role needs, close everything else, on both sides.

## Who Closes What
- `website_lab_2/sop.c`: pipes are created one player at a time, so a forked player only inherits pipes for siblings `< idx`. `player_work` closes all four ends of every earlier sibling pair, then drops the two unused ends of its OWN pair, keeping `s2p[2*idx]` (read) and `p2s[2*idx+1]` (write). `server_work` keeps the write of every `s2p` and the read of every `p2s`, closing the opposite ends right after the fork loop.
- `website_lab_3/sop.c` `create_students`: per fork the child closes the write ends `to[j]` of all already-created individual pipes, plus the read end `tmpfd[1]` it does not own; it keeps `tmpfd[0]` (its downstream read) and `R` (the shared upstream write). The teacher closes each `tmpfd[0]` and, crucially, its own copy of `R[1]` in `main` right after `create_students`, so the only writers left on `R` are the students.
- `website_lab_4/sop.c` `create_players`: the child closes the dealer's read end `bet_r` of the shared pipe and every OTHER player's result write end `res_w[...]`, plus its own result write end `tmpfd[1]`; it keeps `bet_w` (shared upstream write) and `tmpfd[0]` (its result read). The dealer closes each `tmpfd[0]` and its own `bet[1]` after the loop.

The recurring bug it prevents: if the coordinator keeps its copy of the shared upstream WRITE end, the upstream read never reaches EOF even after all workers exit.

## Example
```c
// parent's copy of the shared write end must go, or the reader never sees EOF
create_students(n, to, R[1]);
if (TEMP_FAILURE_RETRY(close(R[1])))   // now only children hold R's write end
    ERR("close");
```

## Common Mistakes
- Leaving the coordinator's own copy of a shared write end open -> upstream read hangs.
- A child not closing sibling ends inherited from earlier forks -> descriptor leak and lingering writers.
- Closing an end you still need (e.g. the read end you were about to use).

## Related
- [create_children](./create_children.md)
- [broken_pipe](./broken_pipe.md)
- [pipe_basics](./pipe_basics.md)
- [client_server_over_pipes](./client_server_over_pipes.md)
