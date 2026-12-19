---
title: "a6: code improvement"
subtitle: "COMP.5340 compiler construction, fall 2026 (group 1)"
date: "december 18, 2026"
---

**group 1:** Hriddhiman Sardar, Adriano Marcelo Vilarga Corbelino II, Jegannarayanan Sivakasiulaganathan, Conor Quinn, Lavish Kumar

# summary

`-O` rewrites the ast before codegen (after typechecking) or before `--print` (without typechecking). The rewrites live in `cfold.c` (constant folding, algebraic identities, double negation) and `dead_branch_elim.c`; `main.c` repeats both passes until neither changes anything. Codegen is unchanged.

# usage

```sh
./bminor --codegen program.bminor program.s -O   # optimized assembly
./bminor --print program.bminor -O               # the program after -O (shows every rewrite)
make test_opt                                    # tests with -O (optimize tests: without and with)
make opt_report                                  # instructions generated with and without -O
```

# passes

## constant folding

Operators whose operands are all literals become a literal:

- Integers: `2 * 3 + 14` -> `20`, `(10 - 4) / 2` -> `3`, `-(3 + 4)` -> `-7`, `+5` -> `5`, `7 % 3` -> `1`, `2 ^ 10` -> `1024`
- Doubles: `1.5 + 2.25` -> `3.75`, `7.0 / 2.0` -> `3.5`
- Comparisons of two literals of the same kind (integers, chars, booleans, doubles): `1 < 2` -> `true`, `'a' == 'b'` -> `false`
- `!` on a literal: `!true` -> `false`
- A literal left side decides `&&` and `||`: `true && b` -> `b`, `false && f()` -> `false`, `true || f()` -> `true` (`f` is not called, as at run time)
- Parentheses around a literal, a name or another parenthesis: `(5)` -> `5`, `(x)` -> `x`, `((x))` -> `x`

The result must match what the program would compute at run time:

- Integers wrap like the hardware (arithmetic on unsigned 64-bit values): `9223372036854775807 + 1` -> `-9223372036854775808`
- Division and modulo are not folded when they would trap (`1 / 0`, `LLONG_MIN / -1`)
- `/` and `%` round toward zero like `idivq`: `7 % -3` -> `1`
- Integer `^` follows the generated loop: an exponent of 0 or less gives `1` (`2 ^ -1` -> `1`)
- A folded double keeps 17 significant digits (`0.1 + 0.2` -> `0.30000000000000004`); `1.0 / 0.0` and comparisons with NaN are not folded
- Global initializers are always folded (even without `-O`), so `g: integer = 2 * 3 - 7;` can go straight into `.data` (`.quad -1`)

## algebraic identities

When both operands are names or literals, the operator is removed even though the name's value is unknown:

- `x + 0`, `0 + x`, `x - 0`, `x * 1`, `1 * x`, `x / 1`, `x ^ 1` -> `x`
- `x * 0`, `0 * x`, `x % 1` -> `0`
- Doubles: `x - 0.0`, `x * 1.0`, `1.0 * x`, `x / 1.0` -> `x`
- `x ^ 2` -> `x * x` (one multiplication instead of the loop)

Function calls are left out because they can carry side effects. For example, in `f() * 0` and `f() + 0`, `f` must still run. Some rewrites that look like identities are left out too, because they would change a result: `0 - x` is `-x`, `0 / x` traps when `x` is 0, `0 ^ x` is `1` when `x <= 0`, `x + 0.0` is `0.0` when `x` is `-0.0`, `x * 0.0` is NaN when `x` is NaN or infinity, and `0.0 / x` is NaN when `x` is `0.0`.

## double negation

`-(-x)` -> `x` and `!(!b)` -> `b`, also through parentheses: `((-(-x)))` -> `x`, `!(!(!b))` -> `!b`, `-(-g())` -> `g()` (the call still runs).

## dead branch elimination

Once a condition is a literal, code that can never run is removed:

- `if (true) A else B` -> `A`, `if (false) A else B` -> `B`, `if (false) A` -> nothing
- `for (init; false; next) body` -> `init` (`body` and `next` never run); without `init`, nothing
- `for (init; true; next) body` -> `for (init;; next) body`
- Conditions that become literals only after folding go too: `if (1 < 2)`, `if (false && f())`

# tests

- `make test_opt` runs every `tests/codegen` program with `-O` against the same `.expected` as without `-O`
- Each `tests/optimize` program must print its `.expected` without and with `-O`, and `--print -O` must print exactly its `.print`
