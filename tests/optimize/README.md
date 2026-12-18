tests for -O (a6): each program must print its .expected output without and with -O
(`make test_opt`), and `--print -O` must print exactly its .print file (what -O did)

- good1: constant folding (integers, parentheses, && and ||, comparsons), wrapping, what must not fold
- good2: -(-x) and !(!x)
