# Client/Server Over Pipes (The Lab Architecture)

## Purpose
All three labs share one shape. Internalize it and the graded task is mostly bookkeeping: a coordinator and N workers, an upstream pipe shared by all workers, and one downstream pipe per worker.

## The Topology
- One coordinator: server (lab 2), teacher (lab 3), dealer (lab 4).
- N workers: players / students / players.
- One shared UPSTREAM pipe, workers -> coordinator. Many writers, one reader. Messages are fixed-size, tagged with the sender, and each sent in a single `<= PIPE_BUF` write so they stay atomic and identifiable (see `pipe_buf_atomic.md`).
- One DOWNSTREAM pipe per worker, coordinator -> that worker. One writer, one reader, so the coordinator can address a single worker.

Lab 2 differs slightly: instead of one shared upstream pipe it gives each player its own `p2s` pipe (still one reader, the server). Labs 3 and 4 use a single shared upstream pipe (`R`, `bet`). Either way the downstream side is always per-worker.

## The Loop
1. Coordinator `fork`s N workers, building pipes and closing unused ends (see `create_children.md`, `closing_descriptors.md`).
2. Round/turn loop: coordinator prompts or reads workers; workers reply upstream; coordinator computes a result (winning card / verdict / lucky number) and sends it downstream.
   - Lab 2: announce NEW ROUND downstream, collect one card upstream per player, score the draw-split, send points.
   - Lab 3: students retry each of 4 stages upstream until they pass; teacher grades and replies downstream; `alarm(2)` ends the lab.
   - Lab 4: players bet upstream; dealer draws and pays 35:1 downstream; players go broke or cash out (10%).
3. Drop-on-broken-link: if a downstream `write` gives `EPIPE` or an upstream `read` gives EOF, the coordinator drops just that worker and continues (`drop_player`, the teacher's `EPIPE`/`continue`). `SIGPIPE` is ignored so this never kills the coordinator.
4. Shutdown: coordinator closes its remaining ends so leftover workers see EOF and exit, then reaps children (`SIGCHLD` handler + final `wait` loop).

## Example
```c
// coordinator side of one turn
if (send_msg(down_w[i], MSG_NEW_ROUND, 0) < 0)
    drop_player(i, ...);                 // EPIPE -> that worker is gone
int type, value;
if (recv_msg(up_r[i], &type, &value) != 1)   // EOF -> worker left
    drop_player(i, ...);
```

## Common Mistakes
- Many readers on the shared upstream pipe — keep exactly one (the coordinator).
- Splitting a tagged message across writes — it can interleave with another worker's.
- Forgetting to drop a peer on broken link, or making it fatal instead of soft.
- Leaving a shared write end open in the coordinator, so the upstream read never reaches EOF at shutdown.

## Related
- [create_children](./create_children.md)
- [closing_descriptors](./closing_descriptors.md)
- [pipe_buf_atomic](./pipe_buf_atomic.md)
- [broken_pipe](./broken_pipe.md)
- [pipe_basics](./pipe_basics.md)
