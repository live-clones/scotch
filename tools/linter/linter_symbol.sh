#! /bin/sh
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
# renaming macros of "module.h" put there. A routine that is not static, and for
# which no "SCOTCH_NAME_INTERN" line was written in "module.h", keeps the name it
# was given in the source, and that name is then exported, where it may collide
# with a name of the program that links Scotch.
#
# Nothing in a compilation says so. Only the symbol table of a built library
# does, which is why this section of the linter reads libraries and not sources,
# and why it has nothing to report until the libraries have been built:
#
#   make scotch ptscotch esmumps ptesmumps
#
# This script reports the exported names that no prefix protects, through
# "linter_symbol.awk", and prints for each the line to write in "module.h".
# Nothing is corrected: only a human knows the section of "module.h" that a name
# belongs to, those sections being ordered by file and then alphabetically.
#
# Usage: linter_symbol.sh [-f] [directory ...]
#          -f : accepted and ignored, as nothing here can be corrected
#
# Where to look is settled, in this order, by:
#
# - SCOTCH_LINTER_LIBDIR, when it is set and not empty: that one directory, and
#   nothing else. It is searched through, so one directory covers a tree holding
#   several libraries, which is why it names one and not a list. Set it before
#   calling "linter.sh", which passes it on by simply not getting in the way: a
#   directory named there that holds no library is a mistake and is reported as
#   one, rather than being passed over in silence;
# - the directories given as arguments, each searched through, which is how this
#   section is run by hand;
# - "lib", then "../lib", then the "lib" of the distribution these scripts belong
#   to, worked out from where they live rather than from the current directory.
#   The first two cover a run from the root of the distribution and a run from
#   "src"; the third covers a run from anywhere else, "tools/linter" included,
#   which is where one naturally is when calling them by hand.

. "`dirname \"$0\"`/linter_common.sh"

lntawk="$lntdir/linter_symbol.awk"

if test ! -f "$lntawk" ; then
  echo "linter_symbol.sh: cannot find \"$lntawk\"" >&2
  exit 1
fi
lntawkchk "$lntawk"

# The name of every symbol that Scotch exports on purpose. The first group holds
# the prefixes that the renaming macros of "module.h" put there, together with
# the MeTiS, ParMeTiS and esmumps interfaces, which exist to be called by their
# own names. The second holds the three esmumps entry points, which MUMPS calls
# unprefixed, and which are therefore given in full.

lntgood='^(SCOTCH_|_SCOTCH|SCOTCHF|scotchf|METIS_|metis_|ParMETIS_|PARMETIS_|parmetis_|_ESMUMPS|ESMUMPSF|ESMUMPSVF|esmumpsf|esmumpsvf)|^(esmumps|esmumpsv|esmumps_strat1)$'

if ! command -v nm > /dev/null 2>&1 ; then
  echo "? linter_symbol.sh: no \"nm\" to read the symbol tables with" >&2
  exit 0
fi

lntlibs=""                                        # The libraries to read

if test -n "${SCOTCH_LINTER_LIBDIR:-}" ; then     # Said outright, so taken at its word
  if test ! -d "$SCOTCH_LINTER_LIBDIR" ; then
    echo "linter_symbol.sh: SCOTCH_LINTER_LIBDIR names \"$SCOTCH_LINTER_LIBDIR\"," >&2
    echo "linter_symbol.sh: which is not a directory" >&2
    exit 1
  fi
  lntlibs=`find "$SCOTCH_LINTER_LIBDIR" -name 'lib*.a' -print 2> /dev/null`
  if test -z "`echo $lntlibs`" ; then
    echo "linter_symbol.sh: SCOTCH_LINTER_LIBDIR names \"$SCOTCH_LINTER_LIBDIR\"," >&2
    echo "linter_symbol.sh: which holds no \"lib*.a\"; build them, or unset it" >&2
    exit 1                                        # A directory named by hand and found wanting
  fi
else
  for lntdirnam in "$@" ; do                      # The directories given, if they hold any
    test -d "$lntdirnam" || continue
    lntlibs="$lntlibs `find \"$lntdirnam\" -name 'lib*.a' -print 2> /dev/null`"
  done
  if test -z "`echo $lntlibs`" ; then             # Nothing given, or nothing found there
    for lntdirnam in lib ../lib "$lntlib" ; do
      test -d "$lntdirnam" || continue
      lntlibs=`find "$lntdirnam" -name 'lib*.a' -print 2> /dev/null`
      test -n "`echo $lntlibs`" && break
    done
  fi

  if test -z "`echo $lntlibs`" ; then
    echo "linter_symbol.sh: no library to read; build them, or name their directory"
    echo "linter_symbol.sh: in SCOTCH_LINTER_LIBDIR"
    exit 0                                        # Not a fault of the code, so not a failure
  fi
fi

lntnbr=0

for lntnam in $lntlibs ; do
  nm -A -g --defined-only "$lntnam" 2> "$lnttmp.err" |
  awk -f "$lntawk" -v good="$lntgood" > "$lnttmp"
  if test -s "$lnttmp.err" ; then                 # An archive that holds no symbol table
    sed "s|^|? linter_symbol.sh: |" < "$lnttmp.err" >&2
  fi

  lntcnt=`grep -c . < "$lnttmp"`
  test "$lntcnt" -eq 0 && continue
  lntnbr=`expr $lntnbr + $lntcnt`

  awk -F'	' '{
    printf "%s\t%s %s\n", $1, $2, $3
    printf "%s\t  #define %s%*s%s\n", $1, $3, \
           ((length ($3) < 28) ? 28 - length ($3) : 1), "", "SCOTCH_NAME_INTERN (" $3 ")"
  }' < "$lnttmp"
done

lntdone "$lntnbr" "exported name(s) left unprotected"
