# Copyright 2026 IPB, Universite de Bordeaux, INRIA & CNRS
#
# This software is governed by the CeCILL-C license under French law
# and abiding by the rules of distribution of free software. You can
# use, modify and/or redistribute the software under the terms of the
# CeCILL-C license as circulated by CEA, CNRS and INRIA at the following
# URL: "http://www.cecill.info".
#
# Scotch style: the trailing backslashes of a continuation block, that is, of a
# maximal run of consecutive lines that all end with a backslash, are aligned on
# a single column, as the terminators of a block of comments are.
#
# The column is the farthest of the columns that the lines of the block already
# use, and of the column that its longest line requires, so that a block is
# never narrowed: several blocks that follow one another are often widened by
# hand so as to share a column, which is a deliberate grouping that must be
# preserved.
#
# This script is run by "linter_backslash.sh", which see. It expects a file in
# which tabulations have been expanded and trailing blanks removed, that is, a
# file on which "linter_tabs.sh" and "linter_spaces.sh" have already been run.
#
# With "check" set, it reports the misaligned blocks on the standard output, one
# line per block, as "file:line<TAB>column<TAB>wanted". Else, it writes the
# corrected file on the standard output.
#
# A line of a block that carries an unbalanced double quote is a string literal
# that spans the line: padding it would change the string, so the whole block is
# reported on the standard error and left untouched.

function flush(  n, col, want, bad, nbr, txt) {   # Settle the block held in line[1..linenbr]
  if (linenbr > 1) {
    want = 0
    bad  = 0
    for (n = 1; n <= linenbr; n ++) {
      txt = line[n]
      sub (/\\$/, "", txt)                        # Code of the line, without the backslash
      sub (/[ \t]+$/, "", txt)                   # nor the blanks that pad it
      code[n] = txt
      col     = length (line[n]) - 1              # Column of the backslash, numbered from zero
      if (col > want)                             # Never narrow a block that was widened by hand
        want = col
      if (length (txt) + 1 > want)                # Nor squeeze a line that is longer than that
        want = length (txt) + 1
      gsub (/\\./, "", txt)                       # Drop the escaped characters before counting
      nbr = gsub (/"/, "\"", txt)
      if (((nbr % 2) != 0) && (bad == 0))         # Keep the first offending line
        bad = n
    }

    if (bad != 0) {                               # A string literal spans one of the lines
      printf "? %s:%d continuation block holds an unterminated string, left untouched\n", \
             FILENAME, linenum[bad] > "/dev/stderr"
      want = 0                                    # So that nothing is changed below
    }

    nbr = 0
    for (n = 1; (want != 0) && (n <= linenbr); n ++) {
      if (length (line[n]) - 1 == want)           # This line already sits where it should
        continue
      nbr ++
      if (check == "")
        line[n] = code[n] sprintf ("%*s", want - length (code[n]), "") "\\"
    }
    if ((check != "") && (nbr > 0))               # Report the block once, on its first line
      printf "%s:%d\t%d\t%d\t%d\n", FILENAME, linenum[1], want, nbr, linenbr
  }

  if (check == "")
    for (n = 1; n <= linenbr; n ++)
      print line[n]
  linenbr = 0
}

BEGIN {
  linenbr = 0
}

{
  if ($0 ~ /\\$/) {                               # A line of a continuation block
    line[++ linenbr] = $0
    linenum[linenbr] = NR
    next
  }
  flush()                                        # The first line that ends the block
  if (check == "")
    print $0
}

END {
  flush()                                        # A block that the file ends in
}
