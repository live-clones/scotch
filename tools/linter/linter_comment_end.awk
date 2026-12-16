#! /usr/bin/awk -f
# Copyright 2026 IPB, Universite de Bordeaux, INRIA & CNRS
#
# This software is governed by the CeCILL-C license under French law
# and abiding by the rules of distribution of free software. You can
# use, modify and/or redistribute the software under the terms of the
# CeCILL-C license as circulated by CEA, CNRS and INRIA at the following
# URL: "http://www.cecill.info".
#
# Scotch style: the terminators of a block of touching code line comments are
# aligned on the farthest column that their texts require, so that a comment
# padded out beyond its neighbours is brought back in. A block whose terminators
# already agree is left untouched, however wide it may be.
# Two line comments on consecutive lines touch when
# the closing slash of the one that starts first lies strictly beyond the column
# of the opening slash of the other. As long as the two markers only share the two
# columns that they occupy, they do not touch, since extending the comments in
# that case would add far too many spaces.
#
# Usage: awk -f linter_comment_end.awk [-v maxcol=N] [-v only=L] [-v check=1] file.c
#          maxcol=N : leave alone any block the target column of which exceeds N
#          only=L   : consider only the block that contains line L
#          check=1  : report the offending lines instead of rewriting the file
#
# In check mode, the exit status is 0 when nothing is to be done and 1 when some
# line is reported, so that any other status denotes a failure of awk itself.
#
# Note: unlike C, awk forbids a space between the name of a user-defined function
# and its opening parenthesis, so the Scotch spacing style cannot apply to the
# calls to "cmtopen", "cmtend" and "touch" below.

function cmtopen(s,  i, j, t) {                  # Column of "/*", or -1
  t = s; sub (/^[ \t]+/, "", t)
  if (t ~ /^#/ || t ~ /^\*/ || t ~ /^\/\*/)       # Preprocessor, block comment, own-line comment
    return (-1)
  if (gsub (/\/\*/, "/*", s) != 1)                # Exactly one opening marker
    return (-1)
  i = index (s, "/*") - 1
  j = index (s, "*/") - 1
  if (j < i || substr (s, j + 3) ~ /[^ \t]/)      # Terminator must close the line
    return (-1)
  if (index (substr (s, j + 3), "*/") > 0)        # Exactly one terminator
    return (-1)
  t = substr (s, 1, i)                            # Guard against a marker inside a string
  if (gsub (/"/, "\"", t) % 2 == 1)
    return (-1)
  t = substr (s, i + 1)                           # Only "/* text */" and "/*+ text +*/" are
  if (t !~ /^\/\*\+? / || t !~ / \+?\*\/$/)        # handled; anything else, such as a comment
    return (-1)                                   # framed with several stars, is left alone
  if ((t ~ /^\/\*\+ /) != (t ~ / \+\*\/$/))        # The two "+" markers must match
    return (-1)
  return (i)
}

function cmtend(s) {                             # Column just past the terminator
  return (index (s, "*/") + 1)
}

function cmtopmk(s,  i) {                         # Opening marker: "/*+" or "/*"
  i = index (s, "/*") - 1
  if (substr (s, i + 1, 3) == "/*+" && substr (s, length (s) - 2) == "+*/")
    return ("/*+")
  return ("/*")
}

function cmtclmk(s) {                             # Closing marker, matching the opening one
  if (cmtopmk(s) == "/*+")
    return ("+*/")
  return ("*/")
}

function cmttext(s,  i, o, c, t) {                # Comment text, stripped of its padding
  i = index (s, "/*") - 1
  o = cmtopmk(s); c = cmtclmk(s)
  t = substr (s, i + 1 + length (o), length (s) - i - length (o) - length (c))
  gsub (/^[ \t]+|[ \t]+$/, "", t)
  return (t)
}

function cmtearly(s,  i, c) {                     # Comment starting before its proper column
  i = index (s, "/*") - 1
  c = substr (s, 1, i)
  sub (/[ \t]+$/, "", c)
  return (i < (length (c) + 1 > 50 ? length (c) + 1 : 50))
}

function cmtnat(s,  i) {                          # End column with a single space on either side
  i = index (s, "/*") - 1
  return (i + length (cmtopmk(s)) + 1 + length (cmttext(s)) + 1 + length (cmtclmk(s)))
}

function touch(ao, ae, bo, be) {                 # Contact of two consecutive comments
  if (ao <= bo)                                   # "ae" and "be" are one past the closing slash
    return (ae - 1 > bo + 1)
  return (be - 1 > ao + 1)
}

{ line[NR] = $0 }

END {
  for (n = 1; n <= NR; n ++) {                    # Gather the per-line comment geometry
    opn[n] = cmtopen(line[n])
    end[n] = (opn[n] >= 0) ? cmtend(line[n]) : -1
  }

  nbr = 0
  for (n = 1; n <= NR; n ++) {                    # Walk the maximal blocks of touching comments
    if (opn[n] < 0)
      continue
    beg = n
    while (n < NR && opn[n + 1] >= 0 &&
           touch(opn[n], end[n], opn[n + 1], end[n + 1]))
      n ++
    if (n == beg)                                 # A lone comment is not a block
      continue

    unif = 1                                      # A block already aligned is left alone,
    for (i = beg + 1; i <= n; i ++)               # however wide it may be
      if (end[i] != end[beg])
        unif = 0
    if (unif != 0)
      continue

    erly = 0
    for (i = beg; i <= n; i ++)                   # A comment that starts before its proper column
      if (cmtearly(line[i]) != 0) {               # is the real fault here, so do not mask it by
        printf "? %s:%d comment starts too early, align it first\n", \
               FILENAME, i > "/dev/stderr"        # padding its neighbours
        erly = 1
      }
    if (erly != 0)
      continue

    want = 0                                      # Target: the farthest column that the comment
    for (i = beg; i <= n; i ++) {                 # texts themselves require, so that a comment
      nat = cmtnat(line[i])                       # padded out too far is brought back in
      if (nat > want)
        want = nat
    }

    if (maxcol != "" && want > maxcol)
      continue
    if (only != "" && (only < beg || only > n))
      continue

    for (i = beg; i <= n; i ++) {
      if (end[i] == want)
        continue
      head = substr (line[i], 1, index (line[i], "/*") - 1)
      omrk = cmtopmk(line[i]); cmrk = cmtclmk(line[i]); text = cmttext(line[i])
      pad  = want - length (head) - length (omrk) - 1 - length (text) - length (cmrk)
      if (pad < 1) {
        printf "? %s:%d cannot be set to column %d\n", FILENAME, i, want > "/dev/stderr"
        continue
      }
      if (check != "")
        printf "%s:%d\t%s\n", FILENAME, i, line[i]
      else
        line[i] = head omrk " " text sprintf ("%*s", pad, "") cmrk
      nbr ++
    }
  }

  if (check == "")
    for (n = 1; n <= NR; n ++)
      print line[n]
  else if (nbr > 0)
    exit (1)
}
