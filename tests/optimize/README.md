tests for -O (a6): each program must print its .expected output without and with -O
(`make test_opt`), and `--print -O` must print exactly its .print file (what -O did)

- good1: constant folding (integers, parentheses, && and ||, comparsons), wrapping, what must not fold
- good2: -(-x) and !(!x)
- good3: x % 1 -> 0 (f() % 1 must still call f)
- good4: integer identities (x + 0, x - 0, x * 1, x * 0, x / 1); 0 - x, 0 / x, f() * 0, f() + 0 must not change
- good5: doubles: folding, x + 0.0, x - 0.0, x * 1.0, x / 1.0, x * 0.0; 0.0 / x and 1.0 / 0.0 must not change
- good6: ^: folding (negative base and exponent, wrapping), x ^ 1, x ^ 2 -> x * x; 0 ^ n must not change
- good7: dead branches: if (true/false) with and without else, folded conditions (1 < 2, false && g()), nested ifs, for (...; false; ...) -> init, for (...; true; ...) -> no condition; if (x < 3) must not change
