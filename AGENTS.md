# Scotch

Scotch and PT-Scotch perform graph partitioning, static mapping and sparse matrix
ordering, sequentially and in parallel. The project started more than thirty years
ago and is still backed by ongoing research. Maintainers read every line of a
contribution, and reject code on the sole ground of stylistic non-compliance, so
each change must be easy to follow and easy to justify.

Read `CONTRIBUTING.md` before you start. It governs; this file only tells an
assistant how to work inside the rules that it sets.

## Contribution Policy

* A bug report is the most welcome use of an AI assistant. Structured analysis and
  a minimal reproducer help the development team, above all when the test data
  cannot be shared.
* An AI-generated bug fix is usually not integrated as it stands. Fixing a bug
  properly often needs an algorithmic change rather than a repair of the symptom,
  so treat a proposed fix as material for discussion, not as a finished patch.
* Submit only code of which you are the author. Contributors outside Inria, the
  CNRS, the University of Bordeaux and Bordeaux INP must sign the Contribution and
  Assignment Agreement in `CAA.md` before their code can be integrated.
* Say which AI tool you used, and keep a human in charge of the change. You must
  understand every line and be able to justify it in review.
* Base a contribution on the most recent `master` branch. Issues live on Inria's
  GitLab at <https://gitlab.inria.fr/scotch/scotch/>, which needs an account that
  the development team creates, not on a GitHub mirror.
* Put tests in separate commits, and documentation updates in separate commits
  again.

## Project Architecture

* `src/libscotch`: the sequential and parallel library. Files named `d*` hold the
  distributed (PT-Scotch) counterparts of the sequential structures.
* `src/scotch`, `src/esmumps`, `src/libscotchmetis`: the command-line programs, the
  MUMPS ordering interface, and the MeTiS compatibility layer.
* `src/check`: the test programs and the `check` targets.
* `doc/src/maint`: the maintenance manual, which is the reference for the coding
  conventions and for the data structures. Read it before you touch the library.
* Graph classes derive from `Graph`: `Bgraph` for bipartitioning, `Kgraph` for
  k-way mapping, `Vgraph` for separation, `Hgraph` for halo graphs, and the `D`
  variants for their distributed forms. A strategy string selects the methods that
  a given class applies, and `parser.c` with `parser_yy.y` and `parser_ll.l`
  compiles those strings.

## Core Working Rules

* Read the surrounding code first and follow it. Reuse the existing helpers rather
  than adding your own.
* Fix a bug at its root cause, in the routine where the cause is, and say so when
  the real fix is larger than the change you propose.
* Never widen the scope of a change on your own initiative. Keep an unrelated
  cleanup for a separate commit.
* Read the actual declaration of a routine or macro in the sources before you call
  it. Do not rely on what its name suggests.
* State in comments what the code does now, never what it used to do.
* Flag a bug that you find but do not fix, so that a human can report it. Do not
  leave a comment or a workaround that reads as a bug report.
* Run the tests before you claim that a change works, and say plainly which tests
  you ran and which you did not.

## The Scotch Style

The full rules are in the "Coding style" and "Naming conventions" sections of the
maintenance manual, `doc/src/maint/m_n.tex`. Columns are numbered from zero. What
follows is what an assistant gets wrong most often.

### Spacing

* An expression reads as a sentence whose words are separated by single spaces:
  `if (n == NULL) {` reads "if n is-equal-to NULL then".
* A routine name is a word, so a space separates it from its opening parenthesis:
  `memFree (permtab);`, never `memFree(permtab)`.
* No space follows an opening parenthesis, and none precedes a closing one.
  Brackets are not words and stick to what is on either side of them.
* `&` and unary `*` stick to the word on their right. Binary `*` is a word.
* A semicolon sticks to the word on its left, except after an empty instruction,
  where a single space separates it:
  `for (...; hashtab[hashbas].vertnum != ~0; hashbas --) ;`
* `?` and `:` are words. When a ternary spans several lines, they start each line
  rather than ending the one before.
* An opening brace stays on the line of the keyword it follows. A closing brace
  sits alone, aligned with the line that holds its opening brace.

### Indenting

* Two characters per indent, so every line starts at an even column.
* Never a tab. If your editor inserts them, turn that off.
* The body of a condition or a loop goes on the line below it, except for an empty
  loop body, whose semicolon stays on the loop line.
* `if` starts a new line, except in `else if`.

### Alignment

Align the opening parentheses of consecutive, strongly connected calls, and the
fields of consecutive assignments to the same structure. This is a matter of
opportunity, not a rule to apply everywhere.

The statement above is the one in the same paragraph: a blank line starts a new
paragraph and a change of indentation a new block, so either breaks the alignment,
while a preprocessor directive is transparent — the code below a `#else` or an
`#endif` carries on the paragraph above it, and aligns with it.

A line that has no opening parenthesis of its own to align with is transparent too,
and so breaks nothing: the search carries on above it. Two shapes qualify. The first
one is when the first opening parenthesis is preceded by something other than the
characters of a name, that is, by something outside `[A-Za-z0-9_]` and blanks, as in
`tab[(*ptr) ++] = val;` or `foo[bar (baz)] = 42;`. The call there is a genuine one,
yet what disqualifies the line is that something stands before the parenthesis. The
second one is when the first opening parenthesis is not closed by a parenthesis that
a semicolon follows, the call being only part of a larger expression, as in
`foo (ptr)->fld = bar (1);`.

Do **not** align when the parenthesised parts would not overlap. Concretely, do not
pad a statement to bring its opening parenthesis under the one above when its own
closing parenthesis would then fall before that column:

```c
  errorPrint ("orderLoad: bad input (2)");
  return (1);                                     /* Ends before "errorPrint (" */

  memFree (permtab);
  return  (1);                                    /* Here, the parts do overlap */

  errorPrint ("archDeco2ArchBuild: out of memory (2)");
  memFree    (termtab);                           /* Aligned on the line above */
  return (1);                                     /* Hence no overlap any more */
```

Beware that moving a `return` sideways drags its trailing comment with it; put the
comment back at its column. `tools/linter/linter.sh -f` does both, in that order.

### Comments

* C-style only, `/* ... */`. Never `//`.
* A line comment starts at character 50, or one character after the code when the
  code is longer, separated from it by a single blank.
* Two line comments on consecutive lines touch when the closing slash of the one
  that starts first lies at least two columns beyond the other's opening slash, by
  the same logic as parentheses. Markers that merely share the two columns they
  occupy do not touch. Comments that touch form a block whose terminators align on
  the farthest column their texts require, so an over-padded comment is brought
  back in; a block whose terminators already agree is left as it is, however wide.
  Comments that do not touch have independent terminators.
* A comment that does not start at its proper column is itself at fault, whether it
  starts before that column or is padded out past it. Move it, never pad its
  neighbours out to meet it. A comment too far right comes back however far out it
  is, even where it was padded to line up with the comment above.
* The one gap that is deliberate is a single blank between the code and a comment
  starting well short of column 50: such a comment is glued to the code on purpose,
  the way a marker or a `TODO` note is, and stays where it is.
* Comment text starts with a capital, carries no final punctuation, and is written
  in the imperative and in the positive, asking no question.
* A block comment opens with `/*`, closes with `*/` on its own line, and has `**`
  at column zero on each intermediate line, with text one space after the marker.
  Its text is made of titles or of full sentences that end with a dot.
* A structure field comment in a header uses `/*+ ... +*/`.
* A comment framed with several stars, such as `/*** ... ***/`, is laid out on
  purpose. Leave it alone, and do not write a new one.
* The header block of a file ends each line with `**/` preceded by at least two
  spaces. That two-space rule belongs to header blocks alone; a code line comment
  has a single space before its `*/`, unless it belongs to a block of touching
  comments, as above.
* A comment on `#else` or `#endif` starts one character after the keyword and
  escapes the alignment rules, except between consecutive `#endif` lines.
* Write a comment that explains why something matters, not one that restates the
  code.

### `return` and `goto`

* `return` is written as if it were a call, so its argument is parenthesised:
  `return (1);`.
* Use `goto` only where doing without it would duplicate a long or complex block,
  obscure the code, or cost performance. When the target is a single `return`,
  return directly instead.
* A label is lowercase, short and telling. The standard names are `fail`, `loop`,
  `redo` and `skip`. Several of a kind are numbered in order of **definition**,
  `fail1`, `fail2`, not in order of first use.
* Put the label at the first error of its kind, so that the reader has already met
  it when reaching the `goto`.
* A label starts at column zero, with the colon against it. It shares the line of
  the code that follows when at least one blank fits between them, and otherwise
  takes its own line, with no blank line after it. A blank line for readability
  goes before the label.

### Naming

Names are built from a radical, a suffix and sometimes a prefix, so that a wrong
expression looks wrong: `verttax[edgenum]` cannot be right.

* Radicals: `vert`, `velo`, `vnoh`, `vnum`, `vlbl`, `edge`, `edlo`, `enoh`, `arch`,
  `graf`, `mesh`.
* Suffixes: `nbr` a count, `num` an index, `end` an edge end index, `bas` and `nnd`
  the based bounds of a range, `ptr` a pointer, `tab` an array, `tax` an array
  accessed by based indices, `tnd` the based after-end of an array, `val` a value,
  `sum` a sum.
* Prefixes: `src`, `act`, `ind`, `org`, `tgt`, `coar`, `fine`, `mult`.
* A routine is named after the class it acts on and then the method: `archLoad`,
  `orderSave`. The standard methods are `Alloc`, `Init`, `Free`, `Exit`, `Copy`,
  `Load`, `Save`, `View` and `Check`. Any new class needs a `Check` method, and any
  routine that builds or updates an instance must call it in debug mode.
* A file inclusion marker is `SCOTCH_<file>` for a C file and `SCOTCH_<file>_H` for
  a header, and is added only when another file actually tests it. The `esmumps`
  library uses `ESMUMPS_`.
* Say "prolong" and "prolongation" when a solution is extended from a smaller space
  to a larger one, from a coarse graph to a fine one or from a band graph to the
  original. Never "project".

### Array index basing

Arrays come from C, based at 0, and from Fortran, based at 1, so `baseval` holds
the base and most array references are based with it: `*tax = *tab - baseval`, and
`*tax[baseval]` is always the first cell. Allocate and free `*tab` pointers only.
A loop then reads
`for (vertnum = baseval; vertnum < vertnnd; vertnum ++)`, with
`vertnnd = vertnbr + baseval`.

Forming `*tab - baseval` is, strictly, an out-of-bounds pointer, which is why
`_FORTIFY_SOURCE=3` miscomputes the size of a `*tax` array. See the build section.

### Header blocks

When you modify a file, set the last date of the `DATES` block of the header to the
date of the current working session, **and add the year of that date to the year
list of the `Copyright` line, the very first line of the file, when it is not there
yet.** A working day can run past midnight, so use the date of the shift rather than
the new calendar date when the two differ.

The two live a hundred lines apart, and the cartouche is the one you naturally think
of, so the copyright year is the step that gets forgotten. Do not rely on noticing
it: `tools/linter/linter_copyright.sh` ties the two together and appends the missing
year for you. Run it, or the whole linter, on every file you touched.

How the two fit together, precisely. The cartouche holds one `from :` and one
`to :` date per version. Every time the file is touched for a version, that
version's `to :` date is moved up **and** the year of the day is put in the
copyright line. So:

* the span of a version need not hold all of its years in the copyright line, since
  the file is not touched every year;
* but **every year of the copyright line must belong to the span of some version**;
* and, by definition, the `from :` year and the `to :` year of a block each date a
  touch, so **both bounds of every span must be in the copyright line**, whatever the
  years in between do.

The spans are not in chronological order, because work on a version often starts
before work on the version before it ends, so they are a set of intervals, never a
sequence. Merging two branches merges both the spans and the copyright lines, so the
rule survives a rebase.

The linter checks that, and reports a copyright year that no span covers, a `from :`
that no `to :` closes, a `to :` that no `from :` opens, a year list that does not
ascend, a year later than this year, a date that does not parse, and a date later
than today. It corrects one thing only: a `from :` or `to :` year missing from the
copyright line, which is exactly the mistake of moving the `to :` date up and stopping
there; such a year is a touch by definition, so putting it in is sound. Everything
else it leaves to you, since a year outside every span may mean the year is wrong or
may mean a version block was never written, and nothing in the file says which.

For a one-off clean-up of a sub-tree, `linter_copyright.sh -x` also takes out the
years that no version block covers, the spans being the authoritative record. Settle
every cartouche fault first: a purge is refused on a file whose cartouche is faulty,
because an incomplete set of spans would make sound years look uncovered.

Write the date as `to   : 17 dec 2026`, with the month one of `jan` to `dec` in lower
case: never abbreviate it in French, and never capitalise it.

### Exported names

Nothing in Scotch exports a name of its own. A routine that is not static needs a
`SCOTCH_NAME_INTERN` line in `src/libscotch/module.h`, or it keeps its source name
and the linker shows it to every program that links Scotch. No compilation warns
about this; only the symbol table of a built library does. The same holds for a
global variable, not only for a routine.

So when you add a non-static routine or a global variable, add its `module.h` line
in the same commit. The sections of `module.h` are ordered by file and then
alphabetically within a file; put the line where it belongs rather than at the end.

Then check it, once the libraries are built:

```sh
cd src                                     # Where the Makefile is
make scotch ptscotch esmumps ptesmumps
../tools/linter/linter_symbol.sh           # Or ../tools/linter/linter.sh, which ends with it
```

It prints each unprotected name with the `module.h` line to write for it, already
padded to the column the other lines use. It corrects nothing, since only you know
which section the name belongs in.

Without being told, it looks in `lib`, then `../lib`, then the `lib` of the
distribution the scripts themselves belong to, so it finds the libraries whether you
run from the root, from `src` or from `tools/linter`. For a build tree elsewhere, the
arguments of `linter.sh` are source directories and leave no room to name a library
directory, so name it in `SCOTCH_LINTER_LIBDIR`, which that section reads:

```sh
SCOTCH_LINTER_LIBDIR=build/lib tools/linter/linter.sh src   # From the root of the tree
```

A directory named there that does not exist, or that holds no library, fails rather
than being passed over in silence.

### Continuation blocks

Where consecutive lines all end with a backslash, their backslashes stand in one
column, as comment terminators do. This holds across a whole macro, the `#define`
header line together with its body, and across a whole `SCOTCH_FORTRAN (...)`
invocation, its argument declaration list together with the list that passes them
on. `tools/linter/linter_backslash.sh` checks and corrects that.

## The Style Linter

Several of the rules above bear on blanks alone, so `tools/linter/` checks them, and
corrects most of them. Run it on what you changed before you submit anything:

From the root of the tree:

```sh
tools/linter/linter.sh                        # Report, non-zero status if anything
tools/linter/linter.sh -f                     # Correct
tools/linter/linter.sh -f src/libscotch/foo.c # One file, or one directory
```

A continuation block is only ever widened, never narrowed, because a run of blocks
is often widened by hand so as to share a column.

* The rules of the C code bear on `.c` and `.h` files only. The build files, that
  is, the Makefiles (the `Make.inc` templates included) and the CMake files, are
  only checked by `linter_build.sh`, for trailing blanks and, in the CMake files,
  for tabulations; Makefiles need theirs. The `.y` and `.l` grammars are not
  settled yet, and the generated parser files are skipped.
* The scripts run in the order in which the rules have to be applied, and that
  order matters: tabulations and trailing blanks first, as they void every column
  computation; then the `return` padding; then the start column of the comments,
  since removing a padding drags a trailing comment leftwards; then the alignment
  of the comment terminators, once the comments start where they should; then the
  trailing backslashes, since a continuation line may end with a comment that has
  just been moved. The copyright year has nothing to do with the columns, and comes
  second to last. The exported names come last, and are read from the built
  libraries rather than from the sources.
* Some reports are left to a human, as they call for judgement: a `return` that
  *lacks* a padding, a comment glued to the code (with the comment block that holds
  it), a continuation block holding a string literal that spans one of its lines,
  and every fault of a cartouche date or of a copyright year that the rules above
  describe.
  Settle those yourself; do not pad the neighbours instead. Everything else, a
  `return` padded where the rule asks for none included, is corrected.
* `linter_commit.sh` is deliberately not called by `linter.sh`, so that the
  corrections are reviewed in between. It commits one file per commit, as
  `Style fix` unless `-m` says otherwise, and only a file whose change is exactly
  the change the linter makes: it re-lints the committed version in a scratch
  directory and compares, so your work in progress cannot be swept in and may stay
  staged. A change you settled by hand is not one the linter makes, so it is held
  back; `-a` commits it anyway, with the diff as the only safety net.
* A correcting run exits zero once everything correctable has been corrected, so it
  chains with `git rebase -x` to lint a whole branch commit by commit. Add
  `--empty=drop --no-keep-empty` there, so that an old hand-made `Style fix`
  commit, which holds nothing once its parent is linted, does not survive as an
  empty commit.
* If you edit the scripts: awk forbids a space before the parenthesis of a
  *user-defined* function, so the Scotch spacing does not apply to those calls.
  gawk refuses it, mawk accepts it, so test under both. And never let an awk
  failure pass for "nothing to report": check its exit status.

The linter knows nothing of the rules that call for judgement; those stay yours.

## Memory And Error Handling

* `memAlloc (size)` expands to `malloc ((size) | 8)`, so it never returns `NULL`
  for a zero size. Do not add a `NULL` test that only guards against a zero-sized
  allocation, and do not claim that a zero-sized allocation fails.
* `memAllocGroup` allocates one block whose first member is the group leader. Free
  the leader, and only the leader. `memRealloc` reallocates a block, and
  `memAlloca` will be available from v7.1, where the system supports it.
* A routine usually returns 0 on success and non-zero on error, but some return an
  index, non-negative on success and -1 on error. Where callers must tell cases
  apart, the manual and the routine's own comment give the meaning of each value.
* An error message is `errorPrint ("routineName: what went wrong");`. Number the
  variants of a message in one routine as `(1)`, `(2)` and so on, in the order they
  appear.
* Respect the ownership convention of the class loaders. `archLoad` calls the
  class `archFree` after a failed class loader, so a class loader sets its
  freeable pointers to `NULL` on entry, never frees them itself, and returns the
  error. Check the convention of the class you touch before you add a `memFree` to
  an error path.
* Publish a partially built structure to its owner only once it is complete, so
  that an error path cannot free a field twice.
* Test for overflow by division, never by signed multiplication. Write
  `if (sizeval > (ANUMMAX / archsiz))`, not `if ((archsiz * sizeval) < archsiz)`,
  which is undefined behaviour.
* Call a collective operation on every process of its communicator. Error paths in
  the parallel code are known to desynchronize collectives; that is a deliberate
  trade-off of the maintainers, so do not report it as a defect and do not
  restructure a routine to repair it unless asked.

## Building And Testing

Two build systems coexist and both must keep working.

```sh
# CMake
mkdir build && cd build
cmake -DCMAKE_INSTALL_PREFIX=/path/to/install -DCMAKE_BUILD_TYPE=Release ..
make
env CTEST_OUTPUT_ON_FAILURE=1 ctest

# Makefile
cd src
ln -s Make.inc/Makefile.inc.<platform> Makefile.inc
make scotch ptscotch
make check
make ptcheck
```

* **Use `_FORTIFY_SOURCE` at level 2 at most.** Scotch does not work at level 3,
  because that level misjudges the `*tax` base-shifting idiom and aborts with
  "buffer overflow detected" on any graph whose base is not 0. Several
  distributions now enable level 3 by default from `-O1`, so pass
  `-U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=2` when you build with optimization.
  An abort of this shape is a symptom of your build, not of the code.
* Compile every file you write or change with `-Wall -Wextra`, and report the
  warnings. This catches an unused label, which is the usual trace of an error path
  that you rewrote and left dangling.
* AddressSanitizer and UndefinedBehaviorSanitizer are worth a run for any change to
  memory handling or to a loader, with `ASAN_OPTIONS=detect_leaks=1`. Make sure a
  leak that you report comes from the library and not from your test driver.
* `make check_full` rebuilds with `-DSCOTCH_DEBUG_FULL`, which turns on the
  `Check` methods and the internal assertions. Use it for a change to a data
  structure.
* A `SCOTCH_DEBUG_<MODULE>1` or `2` macro guards debug code per module, and
  `module.h` groups those macros in alphabetical order. Code under such a macro is
  not built normally, so it rots: compile it before you trust it, and add the macro
  to `module.h` if it is missing.

## Tests

* A test must fail without the fix. Compare against an exact or independently
  computed value; a test that only checks that the code runs is not enough.
* Add the test to `src/check`, as a separate commit.
* **Keep `src/check/Makefile` and `src/check/CMakeLists.txt` consistent.** The same
  tests must exist in both, with the same options and the same output file names.
  Reuse an existing line as the model for a new one.
* Use the smallest input that shows the bug, and cover both a base-0 and a base-1
  graph when the change touches indexing.
* Test the public API. Do not reach into internals.

## Documentation

* New code, or an important change to existing code, belongs in the maintenance
  manual, in a separate commit.
* In the "Code explanations" chapter, the routine sections are in alphabetical
  order of routine name. Insert a new one in its place and follow the style of the
  sections around it.
* The manual is a useful knowledge base. Consult it before you ask a question that
  it answers.

## Anti-Patterns

### Padding a `return` that needs none

```c
/* WRONG */
  errorPrint ("orderLoad: bad input (1)");
  return     (1);
/* RIGHT */
  errorPrint ("orderLoad: bad input (1)");
  return (1);
```

### Jumping to a single return

```c
/* WRONG */
  if (intLoad (stream, &vertnbr) != 1) {
    errorPrint ("orderLoad: bad input (1)");
    goto fail;
  }
  ...
fail:
  return (1);
/* RIGHT */
  if (intLoad (stream, &vertnbr) != 1) {
    errorPrint ("orderLoad: bad input (1)");
    return (1);
  }
```

### Testing an overflow by multiplying

```c
/* WRONG */
  if ((archsiz * sizetab[levlnum]) < archsiz) {   /* Signed overflow is undefined */
/* RIGHT */
  if (sizetab[levlnum] > (ANUMMAX / archsiz)) {
```

### Freeing in a class loader what the caller frees

```c
/* WRONG */
  if ((permtab = memAlloc (...)) == NULL) {
    memFree (sizetab);                            /* archLoad frees it again */
    return (1);
  }
/* RIGHT */
  archptr->sizetab = NULL;                        /* Set on entry, freed by archTleafArchFree */
  ...
  if ((permtab = memAlloc (...)) == NULL)
    return (1);
```

### Guarding a zero-sized allocation

```c
/* WRONG */
  if (termnbr < 1) {                              /* "memAlloc (0) may return NULL" */
/* RIGHT: memAlloc ORs the size with 8, so say what you really mean */
  if (termnbr < 1) {                              /* A sub-architecture needs a terminal */
```

### Using a flat enumeration as an operator priority

The `StratTestType` enumeration lists operators one by one, while the strategy
grammar groups them into levels, `+` and `-` together, then `*`, then `%`. Comparing
the enumeration values as if they were priorities makes `stratTestSave` drop the
parentheses of `10-(2-3)`, which then reads back as `(10-2)-3`. Derive a priority
from the grammar level, and remember that the right operand of a left-associative
operator needs parentheses on a tie.
