# `pipe()`

## Purpose
Create an anonymous, unidirectional byte channel. Every IPC channel in these labs is built from `pipe()`.

## Prototype
```c
int pipe(int pipefd[2]);
```

## Common Arguments In These Labs
- `pipefd`: a 2-int array filled in by the call. `pipefd[0]` is the **read** end, `pipefd[1]` the **write** end. Convention is fixed throughout the course.
- Pipes are unidirectional: pick one direction per pipe. A bidirectional player<->server link needs **two** pipes.

## Returns
- `0` on success.
- `-1` on error, `errno` set. Always wrapped in `ERR("pipe")`.

## Used In These Labs
- `website_lab_2/sop.c::create_players` allocates two pipes per player before each fork: `pipe(s2p + 2*i)` (server->player) and `pipe(p2s + 2*i)` (player->server). The flat `s2p`/`p2s` arrays hold both ends of all N pipes.
- `website_lab_3/sop.c::main` creates one **shared** upstream pipe `R` (all students write attempts, teacher reads). `create_students` then makes a private `tmpfd` pipe per student for the downstream verdict channel.
- `website_lab_4/sop.c::main` creates the **shared** `bet` pipe (all players -> dealer). `create_players` makes a per-player `tmpfd` result pipe (dealer -> player i).

## Example
```c
int fd[2];
if (pipe(fd))
    ERR("pipe");
// fd[0] = read end, fd[1] = write end
```

## Common Mistakes / When NOT To Use
- Forgetting that a pipe is one-way: writing to `fd[0]` or reading `fd[1]` fails.
- Calling `pipe()` *after* `fork()` when you need the child to share it - create it before forking so the fd is inherited.
- Leaving both ends open in both processes: nobody ever sees EOF. Each side must `close()` the end it does not use.

## Related
- [fork](./fork.md)
- [close](./close.md)
- [read](./read.md)
- [write](./write.md)
