# `memset()`

## Purpose
Fill a byte range with a constant value. In these labs it does two jobs: zero-padding a fixed-size message frame before packing fields, and zeroing a `struct sigaction` before installing a handler.

## Prototype
```c
void *memset(void *s, int c, size_t n);
```

## Parameters / Common Arguments In These Labs
- `s`: buffer to fill (message frame, `struct sigaction`, flag array).
- `c`: the byte value, almost always `0`.
- `n`: byte count, e.g. `MSG_SIZE` or `sizeof(struct sigaction)`.

## Returns
- Returns `s` (the labs ignore the return value).

## Used In These Labs
- `website_lab_2/sop.c::send_msg` does `memset(buf, 0, MSG_SIZE)` before writing `type` and `value` into the 16-byte frame. The padding bytes between/after the two ints are deterministic zeros, so the fixed-size frame is fully defined and the matching `recv_msg` reads a clean message.
- `sethandler` (all three labs) does `memset(&act, 0, sizeof(struct sigaction))` so every field of the `struct sigaction` (mask, flags) starts cleared before setting `act.sa_handler`. Skipping this leaves `sa_mask`/`sa_flags` as garbage.
- `website_lab_4/sop.c::dealer_work` does `memset(placed, 0, sizeof(int) * n)` at the top of each round to reset the per-player "placed a bet" flags.

## Example
```c
// zero-pad the fixed-size frame, then pack (type,value)
char buf[MSG_SIZE];
memset(buf, 0, MSG_SIZE);
((int *)buf)[0] = type;
((int *)buf)[1] = value;
```

## Common Mistakes / When NOT To Use
- Forgetting to zero a `struct sigaction` -> uninitialized `sa_flags`/`sa_mask` cause erratic signal behavior.
- `memset(p, 0, ...)` right after `calloc` is redundant — `calloc` already zeroed it (see [calloc](./calloc.md)).
- `memset` works on **bytes**; you cannot use it to set an `int` array to a nonzero value like `-1` element-wise.

## Related
- [calloc](./calloc.md)
- [malloc](./malloc.md)
