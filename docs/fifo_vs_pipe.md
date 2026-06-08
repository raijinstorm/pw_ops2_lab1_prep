# FIFO vs Anonymous Pipe

## Purpose
Both are unidirectional in-kernel byte streams with identical breaking and atomicity rules. They differ in how you obtain and connect them.

## Named FIFO
A FIFO is a special file in the filesystem, created with `mkfifo(path, mode)` and reached by any process that knows the path — no shared ancestry needed.
```c
mkfifo(path, S_IRUSR | S_IWUSR | S_IRGRP | S_IWGRP);  // EEXIST is fine to reuse
int fifo = open(path, O_RDONLY);   // direction chosen at open time
```
A blocking `open` waits until the other end is also opened: a reader's `open(O_RDONLY)` blocks until some writer opens it, and vice versa. With `O_NONBLOCK`, `open` returns immediately but the link is unusable until connected (write -> `ENXIO`, read -> EOF). You remove a FIFO with `unlink(path)`.

## Anonymous Pipe
`pipe(fd)` returns a pair of descriptors already connected/open — no path, no waiting to connect. It is shared only by passing the inherited descriptors across `fork()`.

## Why The Split In This Tutorial
The lab MATERIAL Task 1 (see `website_lab/lab_material.md`) is a client/server app where unrelated processes (`cat`, separate client runs) meet on a single shared FIFO addressed by name — a FIFO is the only option because there is no common parent to inherit a pipe.

Labs 2-4 (`website_lab_2/3/4/sop.c`) are single-program topologies: one parent `fork()`s all the workers, so every process shares ancestry. An anonymous pipe fits perfectly — it is created already connected and inherited for free, no path, no `mkfifo`/`unlink`, no connect-time blocking to coordinate. That is why those labs never touch `mkfifo`.

## Rule Of Thumb
- Unrelated processes / addressing by name -> FIFO (`mkfifo` + `open`).
- Parent and its `fork`ed children -> anonymous pipe (`pipe` before `fork`).

## Common Mistakes
- Letting a client `cat` create the path as a regular file before the server `mkfifo`s it (the material's `sleep 1` guards against this race).
- Forgetting FIFOs are still unidirectional: direction is decided at `open` time by `O_RDONLY` vs `O_WRONLY`.

## Related
- [pipe_basics](./pipe_basics.md)
- [broken_pipe](./broken_pipe.md)
- [client_server_over_pipes](./client_server_over_pipes.md)
