# PIPE_BUF and Atomic Writes

## Purpose
`PIPE_BUF` is the size below which a single `write` to a pipe/FIFO is guaranteed not to interleave with writes from other processes. This is the reason every lab uses small, fixed-size messages.

## The Guarantee
- `PIPE_BUF` is 4 KB on Linux; POSIX requires at least 512 bytes (`<limits.h>`).
- A single `write` of `<= PIPE_BUF` bytes is atomic: with many writers on one pipe, that message lands contiguously, never spliced with another's.
- The guarantee covers ONE write only. Splitting a "message" across multiple writes voids it — those pieces can interleave even if the total is `< PIPE_BUF`.
- There is no reverse guarantee: multiple readers on one pipe can steal each other's bytes. The labs therefore use exactly one reader per pipe.

## Used In These Labs
- `website_lab_3/sop.c`: the shared `R` pipe has MANY writers (every student) and ONE reader (the teacher). Each message is a fixed `MSG_SIZE = 4 * sizeof(int)` frame written in a single `write`, so attempts from different students never mix.
- `website_lab_4/sop.c`: every player writes a `bet_msg {pid, amount, number}` to the shared `bet` pipe in one `write`; the struct is far below `PIPE_BUF`, and the comment in the source states this keeps the write atomic. The dealer is the sole reader.
- `website_lab_2/sop.c`: messages are a fixed 16-byte (`MSG_SIZE`) frame holding `(type, value)`, well under `PIPE_BUF`, sent with one `write` in `send_msg`.
- The lab material's variable-length variant (`prog22b.c`) prefixes each message with a one-byte length and still sends the whole thing in a single `write`, so the reader knows where each message ends.

## Why Fixed Size
With many writers and one reader, the reader must know where one message ends and the next begins. Two disciplines work: a fixed message size (labs 2-4), or a length prefix read first (material). Either way, each whole message must fit in, and be sent by, a single `<= PIPE_BUF` write.

## Example
```c
// many writers, one reader: one atomic write per message
bet_msg msg = { getpid(), amount, number };
if (TEMP_FAILURE_RETRY(write(bet_w, &msg, sizeof(msg))) < 0) {
    if (errno == EPIPE) break;   // dealer gone
    ERR("write");
}
```

## Common Mistakes
- Building one logical message with several `write`s — interleaving returns.
- Exceeding `PIPE_BUF` in a single message in a many-writers design.
- Multiple processes reading one pipe — bytes get split unpredictably.

## Related
- [pipe_basics](./pipe_basics.md)
- [client_server_over_pipes](./client_server_over_pipes.md)
- [broken_pipe](./broken_pipe.md)
