# Copyright 2026 IPB, Universite de Bordeaux, INRIA & CNRS
#
# This software is governed by the CeCILL-C license under French law
# and abiding by the rules of distribution of free software. You can
# use, modify and/or redistribute the software under the terms of the
# CeCILL-C license as circulated by CEA, CNRS and INRIA at the following
# URL: "http://www.cecill.info".
#
# Scotch exports no name of its own: every routine and every variable that the
# linker can see from outside a library bears one of the prefixes that the
# renaming macros of "module.h" put there, so that a program may link Scotch
# beside another library without the two colliding.
#
# A routine that is not static, and for which no "SCOTCH_NAME_INTERN" line was
# written in "module.h", keeps the name it was given in the source, and that name
# is then exported. Nothing in a compilation says so; only the symbol table of
# the built library does.
#
# This script reads the output of "nm -A -g --defined-only" on the libraries and
# reports the names that no prefix protects. It is run by "linter_symbol.sh",
# which see.
#
# It expects "good", a regular expression that the name of a legitimately
# exported symbol matches.
#
# Each report is given on the standard output as "library(object)<TAB>type<TAB>
# name". The script cannot correct anything: only a human knows the section of
# "module.h" that a name belongs to, those sections being ordered by file and
# then alphabetically.

{
  if (NF < 3)                                     # A line that bears no symbol at all
    next

  typ = $2
  nam = $3

  if (typ !~ /^[A-Z]$/)                           # A lower-case type is a local symbol, which
    next                                          # the linker does not see from outside
  if (nam ~ good)                                 # A name that a renaming prefix protects
    next

  loc = $1                                        # "library.a:object.o:address"
  sub (/:[0-9a-fA-F]*$/, "", loc)                 # Drop the address of the symbol
  sub (/:/, "(", loc)                             # Name the object as a member of its library

  printf "%s)\t%s\t%s\n", loc, typ, nam
}
