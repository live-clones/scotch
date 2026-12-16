#! /usr/bin/awk -f
# Copyright 2026 IPB, Universite de Bordeaux, INRIA & CNRS
#
# This software is governed by the CeCILL-C license under French law
# and abiding by the rules of distribution of free software. You can
# use, modify and/or redistribute the software under the terms of the
# CeCILL-C license as circulated by CEA, CNRS and INRIA at the following
# URL: "http://www.cecill.info".
#
# Scotch style: a "return" statement is padded so as to align its opening
# parenthesis with that of the statement above only when its own closing
# parenthesis would reach that column.
#
# The statement above is the one that belongs to the same paragraph. A blank line
# starts a new paragraph, and a change of indentation level a new block, so either
# of them breaks the alignment. Preprocessor directives, on the other hand, are
# transparent: the code below a "#else" or a "#endif" carries on the paragraph
# that the code above it started, so the search looks through them. So are the
# lines that align with nothing themselves, which "mateskip" tells, and which see.
#
# This script corrects every "return" that is padded where the rule asks for no
# padding, or for less of it, by removing the blanks in excess. The padding that
# is missing from a "return" is reported with a "?" and left alone, as supplying
# it is a matter of judgement: it may call for the comment of the line to be
# moved as well, and sometimes for the statement above to be padded first.
#
# Usage: awk -f linter_parentheses.awk [-v check=1] file.c
#          check=1 : report the offending lines instead of rewriting the file
#
# In check mode, the exit status is 0 when nothing is to be done and 1 when some
# line is reported, so that any other status denotes a failure of awk itself.
#
# Note: unlike C, awk forbids a space between the name of a user-defined
# function and its opening parenthesis.

function indent(s,  t) {                          # Leading blanks of a line
  t = s; sub (/[^ \t].*$/, "", t)
  return (t)
}

function matefind(n,  j) {                        # Line that a "return" aligns with, or 0
  for (j = n - 1; j >= 1; j --) {
    if (line[j] ~ /^[ \t]*#/)                     # Preprocessor directives are transparent
      continue
    if (line[j] ~ /^[ \t]*$/)                     # A blank line starts a new paragraph
      return (0)
    if (indent(line[j]) != indent(line[n]))       # A change of indentation starts a new block
      return (0)
    if (mateskip(line[j]))                        # A line that aligns with nothing is looked
      continue                                    # through, as a directive is
    return (j)
  }
  return (0)
}

function mateclose(t, i,  dep, k, c, quo) {       # Where the parenthesis opened at "i" closes
  dep = 0                                         # within the line, or 0 if it does not
  quo = ""                                        # The quote looked for, within a literal
  for (k = i; k <= length (t); k ++) {
    c = substr (t, k, 1)
    if (quo != "") {                              # A parenthesis within a string or a character
      if (c == "\\")                              # literal is a character and nothing more, as
        k ++                                      # in "fprintf (fileptr, \")\\n\");"
      else if (c == quo)
        quo = ""
      continue
    }
    if ((c == "\"") || (c == "'")) {
      quo = c
      continue
    }
    if (c == "(")
      dep ++
    else if (c == ")") {
      dep --
      if (dep == 0)
        return (k)
    }
  }
  return (0)
}

# Whether a line is to be looked through, being no reference of its own. Two shapes
# are: one whose first opening parenthesis is preceded by something other than the
# characters of a name, that is, by something outside "[A-Za-z0-9_]" and blanks, as
# in "tab[(*ptr) ++] = val;" or "foo[bar (baz)] = 42;", where the call is a genuine
# one but is not what the line opens with; and one whose first opening parenthesis
# is not closed by a parenthesis that a semicolon follows, the call being only a
# part of a larger expression, as in
# "archArch (archptr)->clasptr = archClass2 (\"deco\", 1);".
#
# Neither aligns with anything, so neither breaks an alignment: the search carries
# on above them, as it does through the preprocessor directives.

function mateskip(s,  t, i, k) {
  t = s
  sub (/[ \t]*\/\*.*$/, "", t)                    # Drop any trailing comment
  sub (/[ \t]+$/, "", t)
  i = index (t, "(")
  if (i == 0)                                     # No parenthesis at all, so a reference of
    return (0)                                    # its own, aligning with nothing
  if (substr (t, 1, i - 1) !~ /^[ \t]*[A-Za-z0-9_]*[ \t]*$/)
    return (1)                                    # Something stands before the parenthesis
  k = mateclose(t, i)
  if ((k == 0) || (substr (t, k + 1) !~ /^[ \t]*;$/))
    return (1)                                    # The call is part of a larger expression
  return (0)
}

function mateopen(s,  t, i) {                     # Column, within the trimmed statement, of the
  t = s                                           # opening parenthesis of a preceding call, or -1
  sub (/[ \t]*\/\*.*$/, "", t)                    # Drop any trailing comment
  sub (/[ \t]+$/, "", t)
  i = index (t, "(")
  if (i < 2)
    return (-1)
  sub (/^[ \t]+/, "", t)
  return (index (t, "(") - 1)
}

{ line[NR] = $0 }

END {
  nbr = 0
  for (n = 1; n <= NR; n ++) {
    t = line[n]
    sub (/[ \t]*\/\*.*$/, "", t)                  # Drop any trailing comment
    sub (/[ \t]+$/, "", t)
    if (t !~ /^[ \t]*return[ \t]+\(.*\);$/)
      continue

    pad = length (t) - length (indent(t)) - 6     # Current padding, before "("
    sub (/^[ \t]*return[ \t]+\(/, "", t)
    sub (/\);$/, "", t)
    expr = t
    pad = pad - length (expr) - 3

    mate = -1                                     # Geometry of the statement above
    matn = matefind(n)
    if (matn > 0)
      mate = mateopen(line[matn])

    rend = 8 + length (expr)                      # Closing parenthesis, un-padded
    want = (mate >= 0 && rend >= mate) ? mate - 6 : 1
    if (want < 1)                                 # A single blank already carries the
      want = 1                                    # parenthesis past a short name above

    if (pad == want)
      continue

    if (pad < want) {                             # A missing padding is left to a human
      printf "? %s:%d return statement lacks a padding of %d blank(s)\n", \
             FILENAME, n, want - pad > "/dev/stderr"
      continue
    }

    nbr ++
    if (check != "")
      printf "%s:%d\texcess padding (%d, should be %d)\n", FILENAME, n, pad, want
    else {                                        # Drop the blanks in excess, which are all
      match (line[n], /^[ \t]*return[ \t]+\(/)    # the ones just before the parenthesis
      line[n] = substr (line[n], 1, RLENGTH - 1 - (pad - want)) substr (line[n], RLENGTH)
    }
  }

  if (check == "") {
    for (n = 1; n <= NR; n ++)
      print line[n]
  }
  else if (nbr > 0)
    exit (1)
}
