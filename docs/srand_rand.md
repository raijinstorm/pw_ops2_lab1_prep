# `srand()` / `rand()`

## Purpose
`srand()` seeds the pseudo-random generator; `rand()` returns the next value in `[0, RAND_MAX]`. Each forked child reseeds so siblings make **different** choices instead of replaying the parent's stream.

## Prototype
```c
void srand(unsigned int seed);
int  rand(void);
```

## Parameters / Common Arguments In These Labs
- `seed`: a per-process value. Parents seed `srand(getpid())`; children that need wall-clock divergence seed `srand(getpid() ^ time(NULL))`.
- `rand()` takes no arguments; ranged values come from `rand() % span` (or the `rand_range` helper).

## Returns
- `rand()`: an `int` in `[0, RAND_MAX]`.
- `srand()`: nothing.

## Used In These Labs
- `website_lab_2/sop.c`: parent seeds `srand(getpid())` in `main`; each player reseeds `srand(getpid() ^ time(NULL))` in `player_work`, then draws `rand() % 1000 < FAIL_PROMILLE` for the 5% mid-round failure and `rand() % left` to pick the k-th unused card.
- `website_lab_3/sop.c`: parent seeds in `main`; each `student_work` calls `srand(getpid())` and draws skill `k`, wait time, and attempt via `rand_range`. The teacher uses `rand_range` for stage difficulty `d` in `teach`.
- `website_lab_4/sop.c`: both `player_work` and `dealer_work` seed `srand(getpid() ^ time(NULL))`; players draw `msg.amount = 1 + rand() % balance`, `msg.number = rand() % (MAX_NUMBER+1)`, and `rand() % 100 < CASHOUT_PERCENT`; the dealer spins `lucky = rand() % (MAX_NUMBER+1)`.

## Example
```c
srand(getpid() ^ time(NULL));        // diverge from parent and siblings
int number = rand() % (MAX_NUMBER + 1);  // pick a number in [0,36]
```

## Common Mistakes / When NOT To Use
- **Not** reseeding in the child: every player would `rand()` the same sequence, so card/number draws would be identical. `getpid()` (and `^ time(NULL)`) breaks the tie.
- `rand() % n` is only valid for `n > 0`; `1 + rand() % balance` guards against a zero stake when `balance >= 1`.
- Modulo bias is fine for these labs, but do not rely on `rand()` for anything security-sensitive.

## Related
- [rand_range](./rand_range.md)
- [nanosleep](./nanosleep.md)
