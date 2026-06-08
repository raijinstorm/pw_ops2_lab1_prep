# `free()`

## Purpose
Release a heap block obtained from `malloc`/`calloc`. Because children inherit the parent's heap across `fork`, **both** the parent and every child must free their copies before `exit` to stay leak-clean under ASan/Valgrind.

## Prototype
```c
void free(void *ptr);
```

## Parameters / Common Arguments In These Labs
- `ptr`: a pointer previously returned by `malloc`/`calloc`, or `NULL` (a no-op).

## Returns
- Nothing. Using `ptr` after `free` is undefined behavior.

## Used In These Labs
- `website_lab_2/sop.c`: the child frees `s2p` and `p2s` in `create_players` right after `player_work` returns; `player_work` itself frees the `used` deck on **both** exit paths (normal loop end and the 5% early-failure branch). The parent frees `s2p`/`p2s` in `main` and `active`/`points`/`card` at the end of `server_work`.
- `website_lab_3/sop.c`: the child frees `to` inside `create_students` (case 0) before running `student_work`, since it never writes to those ends. The parent frees `to`/`pids`/`points` in `main`.
- `website_lab_4/sop.c`: the child frees `res_w` and `pids` in `create_players` (case 0) before `player_work`. The dealer frees `placed` at the end of `dealer_work` and `res_w`/`pids` in `main`.

## Example
```c
switch (fork()) {
    case 0:
        student_work(tmpfd[0], R);
        free(to);            // child never needs the parent's write-end table
        exit(EXIT_SUCCESS);
}
```

## Common Mistakes / When NOT To Use
- Forgetting the **child** free: the child has its own copy of every inherited heap block; only freeing in the parent still leaks in each child.
- Missing a free on an early `exit` path (lab2's 5%-failure branch frees `used` before exiting).
- Double free or use-after-free: free exactly once per process, and stop touching the pointer afterward.

## Related
- [malloc](./malloc.md)
- [calloc](./calloc.md)
