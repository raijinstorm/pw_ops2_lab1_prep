# `calloc()`

## Purpose
Allocate a **zero-initialized** array on the heap. Used where the initial value must be 0/false: a fresh point tally, or a per-element "tracking" array (cards used, flags) that starts all-clear.

## Prototype
```c
void *calloc(size_t nmemb, size_t size);
```

## Parameters / Common Arguments In These Labs
- `nmemb`: element count (`m` cards, `n` students).
- `size`: per-element size, e.g. `sizeof(char)` for a byte flag, `sizeof(int)` for a counter.

## Returns
- Pointer to `nmemb * size` zeroed bytes.
- `NULL` on failure -> wrapped in `ERR(...)`.

## Used In These Labs
- `website_lab_2/sop.c::player_work` allocates the deck tracker `char *used = calloc(m, sizeof(char))`. Zero-init means every card starts unplayed; the player flips `used[i] = 1` as it draws, and `calloc` guarantees no stale "already used" bytes.
- `website_lab_3/sop.c::main` allocates `int *points = calloc(n, sizeof(int))` so every student's score starts at 0 without an explicit init loop (contrast lab2's `malloc`'d `points` that is zeroed by hand).

## Example
```c
// deck of M cards, each usable once; all start unplayed (0)
char *used = calloc(m, sizeof(char));
if (NULL == used)
    ERR("calloc");
```

## Common Mistakes / When NOT To Use
- Do not double-zero: if you `calloc` you do not need a `memset(p, 0, ...)` afterward.
- `calloc` zeroing means all-bits-zero, which is `0` for ints and `'\0'` for chars but **not** a valid `NULL` on exotic platforms (irrelevant here, but worth knowing).
- The child in lab2 must still [free](./free.md) `used` on every exit path (normal end **and** the 5% early-failure branch) or it leaks.

## Related
- [malloc](./malloc.md)
- [free](./free.md)
- [memset](./memset.md)
