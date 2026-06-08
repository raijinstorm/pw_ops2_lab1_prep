# Fixed-Size Message Framing Over Pipes

## Purpose
A pipe is a raw byte stream with no record boundaries. These labs impose structure by sending **fixed-size frames**: every message is exactly the same number of bytes, so a single `read` of that size always returns exactly one whole message. Because each frame is far smaller than `PIPE_BUF`, the `write` is atomic and frames from different writers on a shared pipe never interleave.

## The Pattern
- Pick a fixed frame size `S` (a few ints or a small struct).
- Writer: fill a buffer of size `S`, `write(fd, buf, S)` in one call.
- Reader: `read(fd, buf, S)`; a return of `S` is one message, `0` is EOF (all writers closed), and a short count is a hard error (`ERR`).
- The reader knows boundaries purely from the count — there is no length prefix or delimiter, the size *is* the protocol.

## Why Fixed Size + `<< PIPE_BUF` = Atomic
POSIX guarantees that a `write` of at most `PIPE_BUF` (>= 512, usually 4096) bytes to a pipe is atomic: it is not interleaved with other writers' data. With a shared upstream pipe (lab3, lab4), many child processes write concurrently; keeping each frame well under `PIPE_BUF` means the dealer/teacher always reads one sender's frame intact, tagged with that sender's pid.

## Used In These Labs
- `website_lab_2/sop.c`: `#define MSG_SIZE 16`. `send_msg(fd,type,value)` zeroes a 16-byte buffer, stores two ints via `((int*)buf)[0]=type; [1]=value;`, and writes it. `recv_msg` reads 16 bytes, returning `1` on a full frame and `0` on EOF. Carries `(type, value)` for `MSG_NEW_ROUND` / `MSG_CARD` / `MSG_POINTS`.
- `website_lab_3/sop.c`: `MSG_INTS = 4`, `MSG_SIZE = 4*sizeof(int)`. `pack_msg(buf,type,pid,stage,value)` packs `(type, pid, stage, value)`; the pid field is what lets the teacher map a frame back to a student on the shared pipe `R`. Readers check `c == MSG_SIZE`.
- `website_lab_4/sop.c`: a real struct frame `bet_msg { pid_t pid; int amount; int number; }`, written/read with `sizeof(msg)`. `amount == LEAVE` (0) is an in-band "I'm leaving" frame on the shared bet pipe; the dealer reads `sizeof(msg)` and dispatches by `find_player(pids, n, msg.pid)`.

## Common Mistakes
- Sending variable-length text and assuming one `read` returns one line — pipes coalesce/split freely; you must frame.
- Frames near or above `PIPE_BUF` on a shared pipe: writes can interleave and the reader gets garbage.
- Treating a short read as recoverable. With fixed frames a partial count means a real fault, so `ERR` it; only `0` is the legitimate EOF.
- Forgetting that struct frames can carry padding — fine within one program, but never send a struct between machines/ABIs this way.

## Related
- [temp_failure_retry](./temp_failure_retry.md)
- [drop_peer](./drop_peer.md)
- [create_children](./create_children.md)
