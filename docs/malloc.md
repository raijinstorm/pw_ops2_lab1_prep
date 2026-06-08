# `malloc()`

## Purpose
Allocate an uninitialized heap block. These labs use it for the parent's per-child arrays (pid tables, fd tables, point/score arrays) whose size is only known at runtime from the `N`/`n` argument.

## Prototype
```c
void *malloc(size_t size);
```

## Parameters / Common Arguments In These Labs
- `size`: byte count, always `count * sizeof(elem)`, e.g. `sizeof(int) * 2 * n` for a paired pipe-fd table.

## Returns
- Pointer to the block on success.
- `NULL` on failure -> wrapped in `ERR("malloc")`.

## Used In These Labs
- `website_lab_2/sop.c::main` allocates `s2p` and `p2s` (each `sizeof(int) * 2 * n`, two fds per player). `server_work` adds `active`, `points`, and `card` arrays (`sizeof(int) * n`).
- `website_lab_3/sop.c::main` allocates `to` (per-student write ends) and `pids` (`points` is `calloc`'d, see [calloc](./calloc.md)). `teach` itself uses fixed stack buffers, not the heap.
- `website_lab_4/sop.c::main` allocates `res_w` (per-player result write ends) and `pids`; `dealer_work` allocates the per-round `placed` flags array.

## Example
```c
int *s2p = malloc(sizeof(int) * 2 * n);
int *p2s = malloc(sizeof(int) * 2 * n);
if (NULL == s2p || NULL == p2s)
    ERR("malloc");
```

## Common Mistakes / When NOT To Use
- Returned memory is **uninitialized**: lab2's `server_work` explicitly loops to set `active[i] = 1`, `points[i] = 0`. If you need zeros, use [calloc](./calloc.md) instead.
- Children inherit these heap blocks across `fork`; each child must [free](./free.md) them before `exit` to keep sanitizer runs leak-clean (see `create_players`/`create_students`).
- Always check for `NULL`; do not assume allocation succeeds.

## Related
- [calloc](./calloc.md)
- [free](./free.md)
- [atoi](./atoi.md)
