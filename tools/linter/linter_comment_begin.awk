#! /usr/bin/awk -f
# Copyright 2026 IPB, Universite de Bordeaux, INRIA & CNRS
#
# This software is governed by the CeCILL-C license under French law
# and abiding by the rules of distribution of free software. You can
# use, modify and/or redistribute the software under the terms of the
# CeCILL-C license as circulated by CEA, CNRS and INRIA at the following
# URL: "http://www.cecill.info".
#
# Scotch style: a code line comment starts at column 50, or one character after
# longer code, separated from it by a single blank.
#
# This script moves every code line comment that does not start at that column,
# in either direction, however far out it is. The single case where the gap is
# there on purpose is a comment separated from the code by a single blank and
# starting before column "gluecol": such a comment is glued to the code, the way
# a marker or a "TODO" note is, and is left where it is, with a "?" report.
#
# Own-line comments are not touched, nor are the comments of preprocessor lines,
# "#endif /* SCOTCH_PTHREAD */" being the plain way of closing a conditional.
#
# Usage: awk -f linter_comment_begin.awk [-v gluecol=N] [-v check=1] file.c
#          gluecol=N : a comment one blank after the code and starting before
#                      that column is held to be glued to it
#          check=1   : report the offending lines instead of rewriting the file
#
# In check mode, the exit status is 0 when nothing is to be done and 1 when some
# line is reported, so that any other status denotes a failure of awk itself.
#
# Note: unlike C, awk forbids a space between the name of a user-defined function
# and its opening parenthesis, so the Scotch spacing style cannot apply to the
# calls to "cmtopen" and "cmtwant" below.

BEGIN {
  if (cmtcol == "")                               # Proper start column of a comment
    cmtcol = 50
  if (gluecol == "")                              # Before that, and one blank after the
    gluecol = 32                                  # code, a comment is glued to it
}

function cmtopen(s,  i, j, t) {                  # Column of "/*", or -1
  if (gsub (/\/\*/, "/*", s) != 1)                # Exactly one opening marker
    return (-1)
  i = index (s, "/*") - 1
  j = index (s, "*/") - 1
  if (j < i || substr (s, j + 3) ~ /[^ \t]/)      # Terminator must close the line
    return (-1)
  if (index (substr (s, j + 3), "*/") > 0)        # Exactly one terminator
    return (-1)
  t = substr (s, 1, i)                            # The code that precedes the comment
  if (t ~ /^[ \t]*$/ || t ~ /^[ \t]*#/)           # Own-line and preprocessor comments
    return (-1)                                   # are not code line comments
  if (t !~ /[ \t]$/)                              # A blank must separate them
    return (-1)
  if (gsub (/"/, "\"", t) % 2 == 1)               # Guard against a marker inside a string
    return (-1)
  return (i)
}

function cmtcode(s,  i, t) {                     # Column just past the code, or -1
  i = index (s, "/*") - 1
  t = substr (s, 1, i)
  sub (/[ \t]+$/, "", t)
  return (length (t))
}

function cmtwant(s) {                            # Column the comment should start at
  return (cmtcode(s) + 1 > cmtcol ? cmtcode(s) + 1 : cmtcol)
}

{ line[NR] = $0 }

END {
  nbr = 0
  for (n = 1; n <= NR; n ++) {                    # Gather the per-line comment geometry
    opn[n] = cmtopen(line[n])
    wnt[n] = (opn[n] >= 0) ? cmtwant(line[n]) : -1
  }

  for (n = 1; n <= NR; n ++) {
    if (opn[n] < 0 || opn[n] == wnt[n])
      continue

    if (opn[n] == cmtcode(line[n]) + 1 && opn[n] < gluecol) {
      printf "? %s:%d comment glued to the code, left at column %d\n", \
             FILENAME, n, opn[n] > "/dev/stderr"  # A single blank after the code is
      continue                                    # the one gap that is deliberate
    }

    nbr ++
    if (check != "")
      printf "%s:%d\t%s\n", FILENAME, n, line[n]
    else
      line[n] = substr (line[n], 1, cmtcode(line[n])) \
                sprintf ("%*s", wnt[n] - cmtcode(line[n]), "") \
                substr (line[n], opn[n] + 1)
  }

  if (check == "") {
    for (n = 1; n <= NR; n ++)
      print line[n]
  }
  else if (nbr > 0)
    exit (1)
}
