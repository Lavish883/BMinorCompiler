
### assignment number
ASSIGN = 5

### strict flags for develompent and testing
# CC       = gcc -std=c17 -Wall -Wextra -Weverything -Wno-unsafe-buffer-usage -Wno-unused-macros -Wno-pre-c11-compat -Wno-declaration-after-statement -Wno-unused-const-variable -pedantic -Wc11-extensions -fno-gnu89-inline

### NOTE: use this for submission (we want most compliance from grader's compiler)
CC      = gcc

ARTIFACT = bminor

# BSD/MacOS compat
FLEX = flex
BISON = bison

### NOTE: keep artifact the first recipe
$(ARTIFACT): scanner.out.o parser.out.o main.o type.o expr.o stmt.o decl.o param_list.o helpers.o symbol.o stack.o hash_table.o scratch.o label.o cfold.o
	$(CC) $^ -o $@ -lm

### out recipes
scanner.out.c: scanner.flex parser.out.h
	$(FLEX) -o $@ $<

scanner.out.o main.o: parser.out.h

parser.out.o: parser.out.c parser.out.h

%.out.c %.out.h: %.bison
	$(BISON) -d -o $*.out.c $<

%.o: %.c
	$(CC) -g -c $< -o $@

### phony recipes
.PHONY: zip FORCE_PHONY
FORCE_PHONY: # turn phony into a dependency

### NOTE: change this to match the current assignment
test: test_codegen FORCE_PHONY

### NOTE: auto generate all tests like "test_scanner", "test_parser", etc
test_%: tests/% $(ARTIFACT) FORCE_PHONY
	@ find tests -type f \( -name '*.out' \) -delete
	@ sh tests/run_all_tests.sh $< false ./$(ARTIFACT) --$*

### assemble, link and run each codegen test, comparing stdout and exit code with goodN.expected
test_run: $(ARTIFACT) FORCE_PHONY
	@ find tests -type f \( -name '*.out' \) -delete
	@ sh tests/run_codegen_tests.sh tests/codegen false ./$(ARTIFACT) library.c

clean: FORCE_PHONY
	find . -type f \( -name '*.out.*' -o -name '*.out' -o -name '*.o' -o -name '$(ARTIFACT)' \) -delete -print
	rm -r $(ZIPNAME) $(ZIPNAME).zip || true

rebuild: FORCE_PHONY
	$(MAKE) clean
	$(MAKE)

### all sources the build needs
SOURCES = main.c decl.c expr.c stmt.c type.c param_list.c helpers.c symbol.c stack.c hash_table.c scratch.c label.c cfold.c
HEADERS = decl.h expr.h stmt.h type.h param_list.h helpers.h symbol.h stack.h hash_table.h scratch.h label.h cfold.h

ZIPNAME = Group1_CC_A$(ASSIGN)
zip: Makefile $(SOURCES) $(HEADERS) library.c scanner.flex parser.bison tests README.md
	rm -r $(ZIPNAME) $(ZIPNAME).zip || true
	mkdir $(ZIPNAME)
	cp -r $^ $(ZIPNAME)
	find $(ZIPNAME) -type f -name '*.out' -delete
	zip -r $(ZIPNAME).zip $(ZIPNAME)
