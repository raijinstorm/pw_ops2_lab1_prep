# Docs Index

These notes cover the APIs, helper wrappers and concepts actually used in lab1_prep's website labs 2-4 (`website_lab_2/sop.c`, `website_lab_3/sop.c`, `website_lab_4/sop.c`), whose theme is FIFO/pipe IPC between a coordinator process and N child workers (see `website_lab/lab_material.md`).

The headline ideas across all three labs:
- pipes are **unidirectional** (`fd[0]` reads, `fd[1]` writes), so a duplex link needs two pipes;
- a process must **close every end it does not use** — including inherited sibling ends — or the reader never sees EOF;
- messages are **fixed-size and `<= PIPE_BUF`** so each `write` is atomic and partners never tear a record;
- a **broken pipe** signals the peer is gone: `read` returns 0 (EOF) for the reader, `write` raises `EPIPE`/`SIGPIPE` for the writer, and the coordinator drops that one peer;
- children are reaped via a **`SIGCHLD` handler** so dead workers do not become zombies;
- an **`alarm(2)` time limit** plus a deliberately interruptible `read` bounds how long a stage may run.

## Pipes & Processes
- [pipe](./pipe.md)
- [fork](./fork.md)
- [read](./read.md)
- [write](./write.md)
- [close](./close.md)
- [wait](./wait.md)
- [kill](./kill.md)
- [exit](./exit.md)

## Signals & Async Events
- [sigaction](./sigaction.md)
- [sethandler](./sethandler.md)
- [sigchld_handler](./sigchld_handler.md)
- [alarm](./alarm.md)
- [sig_atomic_t](./sig_atomic_t.md)

## Timing
- [nanosleep](./nanosleep.md)
- [ms_sleep](./ms_sleep.md)

## Randomness
- [srand / rand](./srand_rand.md)
- [rand_range](./rand_range.md)

## Memory & Strings
- [malloc](./malloc.md)
- [calloc](./calloc.md)
- [free](./free.md)
- [memset](./memset.md)
- [atoi](./atoi.md)

## Lab Helper Wrappers & Patterns
- [ERR](./err.md)
- [TEMP_FAILURE_RETRY](./temp_failure_retry.md)
- [message_framing](./message_framing.md)
- [create_children](./create_children.md)
- [drop_peer](./drop_peer.md)

## Concepts
- [pipe_basics](./pipe_basics.md)
- [fifo_vs_pipe](./fifo_vs_pipe.md)
- [broken_pipe](./broken_pipe.md)
- [pipe_buf_atomic](./pipe_buf_atomic.md)
- [closing_descriptors](./closing_descriptors.md)
- [client_server_over_pipes](./client_server_over_pipes.md)

## Suggested Reading Order
1. `pipe_basics`, `closing_descriptors`, `broken_pipe`, `pipe_buf_atomic`
2. `pipe`, `fork`, `read`, `write`, `close`, `wait`
3. `sigaction`, `sethandler`, `sigchld_handler`, `alarm`, `sig_atomic_t`
4. `create_children`, `message_framing`, `drop_peer`, the `ERR` / `TEMP_FAILURE_RETRY` wrappers
5. `client_server_over_pipes` as the synthesis that ties it all together
