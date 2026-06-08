# The fork + pipe Setup Pattern (`create_players` / `create_students`)

## Purpose
The parent must create the pipes **before** `fork` so the child inherits them, then both sides immediately close every descriptor they will not use. Getting this wrong is the classic pipe bug: a stray copy of a write end keeps the pipe open, and the reader never sees EOF.

## The Pattern
1. Loop over children. For each, `pipe(...)` the per-child pipe(s), then `fork`.
2. In the child: close the unused end(s) of its **own** pipe, plus **every inherited sibling end** from children forked earlier in the loop, plus any shared-pipe end the child does not need. Then run the child body and `exit`.
3. In the parent: after the fork, close the end of the just-made pipe it does not keep, and store the end it does keep in a per-child array.

The ordering matters: a child forked at iteration `i` has inherited the kept ends of children `0..i-1`, so it must close exactly those.

## Used In These Labs
- `website_lab_2/sop.c::create_players` — two pipes per player (`s2p` server->player, `p2s` player->server). Inside `player_work` the child keeps `rfd = s2p[2*idx]` and `wfd = p2s[2*idx+1]`, closes its own two unused ends, and loops `for i in 0..idx` closing **all four** inherited sibling ends. The parent's `server_work` later closes, for every `i`, `s2p[2*i]` (read) and `p2s[2*i+1]` (write) — the ends it never uses.
- `website_lab_3/sop.c::create_students` — one shared upstream pipe `R` (students->teacher) plus a per-student downstream pipe `tmpfd`. The child closes `to[j]` for every earlier sibling `j < i`, closes `tmpfd[1]` (the write end it does not own), and keeps `tmpfd[0]` + the shared `R` write end. The parent closes `tmpfd[0]` and stores `to[i] = tmpfd[1]`.
- `website_lab_4/sop.c::create_players` — shared bet pipe (players->dealer) plus a per-player result pipe `tmpfd` (dealer->player). The child closes `bet_r` (dealer's read end), every other player's `res_w[...]` write end, and its own `tmpfd[1]`; it keeps `bet_w` and `tmpfd[0]`. The parent closes `tmpfd[0]` and stores `res_w[--n] = tmpfd[1]`.

## Example
```c
void create_children(int n, int *to, int R) {
    int tmpfd[2];
    for (int i = 0; i < n; i++) {
        if (pipe(tmpfd))
            ERR("pipe");
        switch (fork()) {
            case 0:
                // close every earlier sibling's kept end we inherited
                for (int j = 0; j < i; j++)
                    if (TEMP_FAILURE_RETRY(close(to[j])))
                        ERR("close");
                if (TEMP_FAILURE_RETRY(close(tmpfd[1])))  // unused own end
                    ERR("close");
                child_work(tmpfd[0], R);
                exit(EXIT_SUCCESS);
            case -1:
                ERR("fork");
        }
        if (TEMP_FAILURE_RETRY(close(tmpfd[0])))  // parent's unused end
            ERR("close");
        to[i] = tmpfd[1];
    }
}
```

## Common Mistakes
- Forgetting to close inherited sibling ends: each leaked write end keeps the read side open, so the reader **never sees EOF** and the parent hangs in `read`.
- Closing in the parent before the fork of later children — they would no longer inherit the pipe they need.
- Leaving the shared pipe's wrong end open in the child (e.g. the dealer's read end), which keeps the parent from ever seeing EOF when all real writers leave.

## Related
- [closing_descriptors](./closing_descriptors.md)
- [drop_peer](./drop_peer.md)
- [message_framing](./message_framing.md)
- [err](./err.md)
