# `atoi()`

## Purpose
Convert a decimal string argument to an `int`. These labs use it once per CLI argument (`N`, `M`, `n`) in `main`, immediately followed by a range check that calls `usage()` on bad input.

## Prototype
```c
int atoi(const char *nptr);
```

## Parameters / Common Arguments In These Labs
- `nptr`: a `argv[i]` string, e.g. the player count or starting money.

## Returns
- The parsed `int`. Returns `0` on a non-numeric string and has **no** error reporting — so the labs validate the result by range, not by `atoi` itself.

## Used In These Labs
- `website_lab_2/sop.c::main`: `int n = atoi(argv[1]); int m = atoi(argv[2]);` then `usage(argv[0])` if `n` is outside `[MIN_PLAYERS, MAX_PLAYERS]` or `m` outside `[MIN_CARDS, MAX_CARDS]`. `argc != 3` also triggers `usage`.
- `website_lab_3/sop.c::main`: `int n = atoi(argv[1]);` validated against `[MIN_STUDENTS, MAX_STUDENTS]`, with `argc != 2` rejected first.
- `website_lab_4/sop.c::main`: `n = atoi(argv[1]); money = atoi(argv[2]);` rejected via `usage` when `n < 1 || money < MIN_MONEY`.

## Example
```c
if (3 != argc)
    usage(argv[0]);
int n = atoi(argv[1]);
int m = atoi(argv[2]);
if (n < MIN_PLAYERS || n > MAX_PLAYERS)
    usage(argv[0]);
```

## Common Mistakes / When NOT To Use
- `atoi` cannot distinguish `"0"` from garbage like `"abc"` (both yield `0`). The labs lean on the subsequent range check; if `0` were a valid value you would need `strtol` with `endptr`/`errno` checking instead.
- It silently truncates/overflows on huge inputs — fine for the small bounded counts here, but never trust it for untrusted or wide-range numbers.
- Always pair it with the `usage()` range guard; an unvalidated `atoi` lets a bad `N` corrupt every array sizing that follows.

## Related
- [malloc](./malloc.md)
