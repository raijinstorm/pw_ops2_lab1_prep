# `rand_range()`

## Purpose
Lab helper returning a uniform-ish integer in the **inclusive** range `[lo, hi]`. Saves repeating the off-by-one-prone `lo + rand() % (hi - lo + 1)` idiom.

## Definition
```c
// inclusive random integer in [lo,hi]
int rand_range(int lo, int hi) { return lo + rand() % (hi - lo + 1); }
```

## Parameters / Common Arguments In These Labs
- `lo`, `hi`: inclusive bounds, with `lo <= hi`. The span `hi - lo + 1` must be positive.
- Relies on a prior `srand()`; in lab3 each student seeds `srand(getpid())` before its first call.

## Returns
- An `int` in `[lo, hi]`. (Carries `rand()`'s modulo bias, irrelevant for these small ranges.)

## Used In These Labs
- `website_lab_3/sop.c::student_work`: skill `int k = rand_range(MIN_SKILL, MAX_SKILL)`; per-attempt sleep `ms_sleep(rand_range(MIN_WAIT_MS, MAX_WAIT_MS))`; attempt strength `int attempt = k + rand_range(MIN_ATTEMPT, MAX_ATTEMPT)`.
- `website_lab_3/sop.c::teach`: stage difficulty `int d = stage_points[stage-1] + rand_range(MIN_DIFF, MAX_DIFF)`, compared against the student's `attempt` to decide pass/fail.

## Example
```c
int d = stage_points[stage - 1] + rand_range(MIN_DIFF, MAX_DIFF);
int pass = attempt >= d;   // harder stages need stronger attempts
```

## Common Mistakes / When NOT To Use
- Calling with `hi < lo` makes the span zero or negative -> division by zero or a bogus modulus. Always pass `lo <= hi`.
- Forgetting that the range is **inclusive** of both ends; `rand_range(1, NUM_STAGES)` can return `NUM_STAGES`.
- Reusing it across processes without reseeding gives correlated sequences (see [srand_rand](./srand_rand.md)).

## Related
- [srand_rand](./srand_rand.md)
- [nanosleep](./nanosleep.md)
