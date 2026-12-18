# README

### Pretty-Printing
```sh
make test_print
```


### Parser
```sh
make test # usually set in Makefile per assignment
make test_parse
```

## Clean up All Non-Source Files
```sh
make clean
```

## Making Homework ZIP
```sh
make zip
```

## Note for macOS Users
If you have `commandlinetools` installed, you may have old bison (v2.x) on your path and at `/usr/bin/bison`. To provide bison 3.x, use `make` while specifying `BISON=custom_bison_path`.

Example:
```sh
make test_scan BISON=/opt/homebrew/opt/bison/bin/bison
make test_parse BISON=/opt/homebrew/opt/bison/bin/bison
make BISON=/opt/homebrew/opt/bison/bin/bison
```

## Note
We renamed `tests/parser` to `tests/parse` to match the parse flag.

## Run instructions

In order to run:
`make clean && make && make test_scanner`

## Note about tests

We found that bad4.bminor and bad9.bminor are not in line with the 2025 spec.

1. bad4.bminor: Expects floats to fail.
1. bad9.bminor: Expects hash to not be a symbol

## code generation (a5)
```sh
./bminor --codegen program.bminor program.s     # x86-64 assembly (gnu syntax)
gcc -no-pie program.s library.c -o program      # link with the runtime library
make test_run                                   # build, run and check tests/codegen/good*.bminor
```
target: x86-64 Linux, System V ABI (e.g. the cs lab servers)

- values live in scratch registers `%rbx %r10-%r15` (variables, parameters and array elements are 8 bytes)
- calls follow the System V ABI (6 integer registers, `%xmm0-7` for doubles, rest on the stack, 16-byte aligned), so B-Minor can call C functions (e.g. `printf`)
- doubles: IEEE 754, computed with sse (`print` uses `%g`)
- arrays: `[length][element 0][element 1]...` (value: pointer to element 0); `#a` reads the length; `array` indexes are bounds-checked at runtime (bad index: error, exit 1); `carray` is unchecked
- `&&` and `||` short-circuit; `x++` returns the old value
- unsupported: arrays of arrays

## Group Members

Hriddhiman Sardar
Adriano Marcelo Vilarga Corbelino II
Jegannarayanan Sivakasiulaganathan
Conor Quinn
Lavish Kumar

## Building
```
make
```

## Running Tests
These make recipes will clean then run tests.
### Scanner
```sh
make test_scan
```
