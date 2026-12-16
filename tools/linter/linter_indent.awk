# Copyright 2026 IPB, Universite de Bordeaux, INRIA & CNRS
#
# This software is governed by the CeCILL-C license under French law
# and abiding by the rules of distribution of free software. You can
# use, modify and/or redistribute the software under the terms of the
# CeCILL-C license as circulated by CEA, CNRS and INRIA at the following
# URL: "http://www.cecill.info".
#
# Scotch style: a line that starts a statement is indented by an even number of
# blanks, since every nesting level adds two of them.
#
# Only a line whose first non-blank character is that of a name, that is, one
# of "[A-Za-z_]", is considered, because a line that starts with anything else
# is either a continuation that is aligned on a column of the line above, which
# may be any column at all, or a brace, a preprocessor directive or a comment.
#
# A line that starts with a name is still not a statement of its own when the
# statement above it is not finished. Two conditions tell that apart, and both
# are needed:
#
# - the parentheses opened above must all be closed, else the line continues a
#   "for" header or an argument list, whose clauses are aligned by hand;
# - the last character of the code above must be one of ";{}:)", else the line
#   continues a declaration, an initializer or an expression that was broken
#   after an operator or a comma. A closing parenthesis is in that set because,
#   every parenthesis being closed, it ends the header of an "if", a "for" or a
#   "while" whose body is the single statement that follows, which is indented
#   like any other. A line that holds "else" alone ends a statement likewise. A
#   preprocessor directive is transparent, and so is a line that ends with a
#   backslash, which the next line continues.
#
# This script is run by "linter_indent.sh", which see. It expects a file in
# which tabulations have been expanded and trailing blanks removed, that is, a
# file on which "linter_tabs.sh" and "linter_spaces.sh" have already been run.
#
# It reports the offending lines on the standard output, one line per case, as
# "file:line<TAB>column". It never corrects, because the rule constrains the
# parity of the column, not its value: the enclosing nesting level, which this
# script does not track, is what says whether the line is to move left or right.

function strip(s,  t, i, c, quo) {                # The code of the line, comments and literals blanked out
  t = ""
  quo = ""                                        # The quote looked for, within a literal
  for (i = 1; i <= length (s); i ++) {
    c = substr (s, i, 1)
    if (cmtflg != 0) {                            # Within a comment that started on an earlier line
      if (substr (s, i, 2) == "*/") {
        cmtflg = 0
        t = t "  "
        i ++
      }
      else
        t = t " "
      continue
    }
    if (quo != "") {
      if (c == "\\") {
        t = t "  "
        i ++
        continue
      }
      if (c == quo)
        quo = ""
      t = t " "
      continue
    }
    if (substr (s, i, 2) == "/*") {
      cmtflg = 1
      t = t "  "
      i ++
      continue
    }
    if ((c == "\"") || (c == "'")) {
      quo = c
      t = t " "
      continue
    }
    t = t c
  }
  return (t)
}

function depth(s,  i, c, n) {                     # Change in parenthesis depth that the code of a line makes
  n = 0
  for (i = 1; i <= length (s); i ++) {
    c = substr (s, i, 1)
    if (c == "(")
      n ++
    else if (c == ")")
      n --
  }
  return (n)
}

BEGIN {
  cmtflg = 0                                      # Not within a comment that spans lines
  parnbr = 0                                      # No parenthesis left open above
  bslflg = 0                                      # Line above does not call for a sequel
  elsflg = 0                                      # Line above is not a bare "else"
  lstchr = ";"                                    # Statement above is finished
}

{
  cmtold = cmtflg                                 # Whether the line starts within a comment
  code   = strip($0)
  bare   = code
  sub (/^[ \t]+/, "", bare)
  sub (/[ \t]+$/, "", bare)

  if ((cmtold == 0) &&                            # A line that a comment starts is not a statement of its own
      (bslflg == 0) &&                            # Nor is the sequel of a line that ends with a backslash
      (parnbr == 0) &&                            # Nor one that closes parentheses opened above
      ((elsflg != 0) ||                           # Nor one that continues the statement above                 #
       (index (";{}:)", lstchr) > 0))) {
    if (match ($0, /^[ ]*[A-Za-z_]/) != 0) {      # If the line starts with the character of a name
      col = RLENGTH - 1                           # Column it starts at, numbered from zero
      if ((col % 2) != 0)
        printf "%s:%d\t%d\n", FILENAME, NR, col
    }
  }

  parnbr += depth(code)
  if (parnbr < 0)                                 # A file of its own may close more than it opens
    parnbr = 0
  bslflg = ($0 ~ /\\$/) ? 1 : 0
  if (bare != "") {
    elsflg = (bare == "else") ? 1 : 0
    lstchr = (substr (bare, 1, 1) == "#") ? ";" : substr (bare, length (bare), 1)
  }
}
