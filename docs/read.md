# `read()`

## Purpose
Pull bytes from a pipe. On a pipe, `read()` blocks until data arrives, returns `0` at EOF (every write end is closed), or `-1` on error.

## Prototype
```c
ssize_t read(int fd, void *buf, size_t count);
```

## Common Arguments In These Labs
- `fd`: a pipe **read** end (`fd[0]`).
- `buf`/`count`: a fixed-size frame (`MSG_SIZE` = 16 bytes in lab2, `MSG_INTS*sizeof(int)` in lab3, `sizeof(bet_msg)` / `sizeof(int)` in lab4). Frames stay well under `PIPE_BUF`, so a matching write is atomic and one `read` yields one whole message.

## Returns
- `> 0`: bytes read. Code checks `c == MSG_SIZE` to confirm a full frame.
- `0`: EOF - all write ends closed. This is the normal "everyone left" signal, **not** an error.
- `-1`: error; `EINTR` if a signal interrupted it.

## Used In These Labs
- `website_lab_2/sop.c::recv_msg` wraps `read` in `TEMP_FAILURE_RETRY`, treats `c < 0` as fatal `ERR("read")`, and returns `0` on EOF so callers (`server_work`, `player_work`) drop the peer or end the round loop.
- `website_lab_4/sop.c::player_work` reads the lucky number from `res_r`; `count == 0` means the dealer closed the pipe, so the player breaks out. `dealer_work` reads bets from the shared `bet_r`; `count == 0` means every writer is gone.
- `website_lab_3/sop.c::teach` reads the upstream `R` **without** `TEMP_FAILURE_RETRY` on purpose: `SIGALRM` must interrupt it. On `EINTR` it checks `time_is_up` and either breaks (out of time) or retries. `student_work` uses plain blocking reads for the attendance prompt and each verdict (`c == 0` -> teacher closed the pipe, out of time).

## Example
```c
ssize_t c = TEMP_FAILURE_RETRY(read(fd, buf, MSG_SIZE));
if (c < 0)
    ERR("read");
if (0 == c)
    return 0;   // EOF: all writers gone
```

## Common Mistakes / When NOT To Use
- Treating `0` as an error - it is the clean end-of-stream and how the loop terminates.
- Wrapping a read in `TEMP_FAILURE_RETRY` when you *want* a signal (`SIGALRM`/`SIGINT`) to break the block - that defeats the timer (see lab3 `teach`).
- Assuming one `read` returns one message for large frames: only guaranteed because these frames are `<= PIPE_BUF` and writes are single and atomic.

## Related
- [write](./write.md)
- [pipe](./pipe.md)
- [close](./close.md)
