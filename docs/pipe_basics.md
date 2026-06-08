# Anonymous Pipe Basics

## Purpose
An anonymous pipe is a unidirectional, in-kernel byte stream created connected. `pipe(fd)` fills a two-element array: `fd[0]` is the read end, `fd[1]` is the write end. Bytes written to `fd[1]` come out of `fd[0]` in order.

## Prototype
```c
int pipe(int fd[2]);  // fd[0] read, fd[1] write
```

## Orientation In These Labs
Note the symmetry with the standard descriptors: `0` is stdin (read), `1` is stdout (write); a pipe gives you `fd[0]` (read) and `fd[1]` (write). The labs lean on this:
- A pipe carries data in ONE direction only. To get two-way traffic you need two pipes. `website_lab_2/sop.c` does exactly this: per player it makes `s2p` (server->player) and `p2s` (player->server).
- The parent creates every pipe BEFORE `fork()`, so each child inherits all the open ends. The direction is then fixed purely by which end each side keeps and which it closes (see `closing_descriptors.md`).
- `website_lab_3/sop.c` and `website_lab_4/sop.c` use one shared upstream pipe (`R` / `bet`) into which many children write, plus one private downstream pipe per child.

## One-Process Deadlock
A pipe has an internal buffer of `PIPE_BUF`. If a single process writes more than fits without any other process reading, the `write` blocks forever — the same process cannot read to drain it because it is stuck in `write`. This is why opening a pipe to talk to yourself is a rare, careful case (the lab material warns about it). In the labs the reader is always a different process, so this deadlock does not arise.

## Example
```c
int fd[2];
if (pipe(fd))                       // fd[0] read, fd[1] write
    ERR("pipe");
// after fork: one side keeps fd[1] to write, the other keeps fd[0] to read
```

## Common Mistakes
- Writing to `fd[0]` or reading from `fd[1]` — backwards; the pipe is unidirectional.
- Expecting a single pipe to be bidirectional. Use two pipes.
- Forgetting that every inherited end must be closed, or the reader never sees EOF (see `broken_pipe.md`).

## Related
- [fifo_vs_pipe](./fifo_vs_pipe.md)
- [closing_descriptors](./closing_descriptors.md)
- [broken_pipe](./broken_pipe.md)
- [pipe_buf_atomic](./pipe_buf_atomic.md)
