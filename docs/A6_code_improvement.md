---
title: "a6: code improvement"
subtitle: "COMP.5340 compiler construction, fall 2026 (group 1)"
date: "december 18, 2026"
---

**group 1:** Hriddhiman Sardar, Adriano Marcelo Vilarga Corbelino II, Jegannarayanan Sivakasiulaganathan, Conor Quinn, Lavish Kumar

# summary

`-O` rewrites the ast after typechecking (before codegen or `--print`), repeating until nothing changes, since one rewrite often enables another (`-(3 + 4)`: `3 + 4` folds to `7`, then `-7` to a literal). all rewrites live in `cfold.c`; codegen is unchanged.

# usage

```sh
./bminor --codegen program.bminor program.s -O   # optimized assembly
./bminor --print program.bminor -O               # the program after -O (shows every rewrite)
make test_opt                                    # tests with -O (optimize tests: without and with)
make opt_report                                  # instructions generated with and without -O
```

# passes

## constant folding

operators whose operands are all literals become a literal:

- integers: `2 * 3 + 14` -> `20`, `(10 - 4) / 2` -> `3`, `-(3 + 4)` -> `-7`, `7 % 3` -> `1`
- comparisons (integers, chars, booleans, doubles): `1 < 2` -> `true`, `'a' == 'b'` -> `false`
- a literal left side decides `&&` and `||`: `true && b` -> `b`, `false && g()` -> `false` (without calling `g`)
- parentheses around a literal or a name: `(5)` -> `5`, `(x)` -> `x`

the result must match what the program would compute at run time:

- integers wrap like the hardware (arithmetic on unsigned 64-bit values)
- division and modulo are not folded when they would trap (`1 / 0`, `LLONG_MIN / -1`)
- comparisons with NaN are not folded
- global initializers are always folded (even without `-O`), so `g: integer = -5;` can go straight into `.data`

## double negation

`-(-x)` -> `x` and `!(!b)` -> `b`, with or without the parentheses (the parser puts a parenthesis node between the two operators, so the rule looks through it).

