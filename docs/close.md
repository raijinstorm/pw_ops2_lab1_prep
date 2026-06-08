# `close()`

## Purpose
Release a file descriptor. On pipes this is load-bearing: EOF reaches a reader only once **every** write end is closed, so disciplined closing is what makes `read` return `0`.

## Prototype
```c
int close(int fd);
```

## Returns
- `0` on success.
- `-1` on error -> fatal `ERR("close")`. Always wrapped in `TEMP_FAILURE_RETRY` here.

## Used In These Labs
- **Per-child close discipline.** After `fork`, each child closes every end it will not use:
  - `website_lab_2/sop.c::player_work` closes all four ends of every inherited sibling pipe (`i < idx`), then drops the two unused ends of its own pair, keeping only `rfd` (own `s2p` read) and `wfd` (own `p2s` write).
  - `website_lab_3/sop.c::create_students` (child branch) closes the write ends `to[j]` of all earlier individual pipes plus `tmpfd[1]`.
  - `website_lab_4/sop.c::create_players` (child branch) closes the dealer's `bet_r` and every sibling's `res_w` write end.
- **Parent symmetry.** `server_work` closes each `s2p` read and `p2s` write it does not use; the lab3/lab4 parents close `tmpfd[0]` / the shared write end (`R[1]`, `bet[1]`) right after forking.
- **Dropping a peer.** `website_lab_2/sop.c::drop_player` closes the server's `s2p` write and `p2s` read for that index and marks it inactive; `website_lab_4/sop.c::drop_player` closes `res_w[i]` and sets it to `-1`.
- **End-of-game EOF.** `server_work` (lab2) and `main` (lab3) close the remaining ends so still-running children see EOF and exit.

## Example
```c
// child: drop the ends it does not own so peers can see EOF
if (TEMP_FAILURE_RETRY(close(s2p[2 * idx + 1])) < 0)
    ERR("close");
if (TEMP_FAILURE_RETRY(close(p2s[2 * idx])) < 0)
    ERR("close");
```

## Common Mistakes / When NOT To Use
- Forgetting one inherited end: that lingering write end keeps the reader blocked forever - it never sees EOF.
- Double-closing a dropped peer's fd: lab4 guards with `res_w[i] != -1`; lab2 guards with `active[idx]`.
- Closing an fd you still need this round, or closing in the wrong process.

## Related
- [pipe](./pipe.md)
- [fork](./fork.md)
- [read](./read.md)
- [exit](./exit.md)
