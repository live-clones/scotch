# Copyright 2026 IPB, Universite de Bordeaux, INRIA & CNRS
#
# This software is governed by the CeCILL-C license under French law
# and abiding by the rules of distribution of free software. You can
# use, modify and/or redistribute the software under the terms of the
# CeCILL-C license as circulated by CEA, CNRS and INRIA at the following
# URL: "http://www.cecill.info".
#
# Common definitions of the Scotch style linter scripts. This file is not a
# script of its own: it is sourced by the others.

# A script may set "lntopts" to its own argument list, for "-h", before sourcing
# this file; "[-f] [directory ...]" is assumed when it does not. The list is given
# whole, the directories included, since not every script takes any.

lntdir=`dirname "$0"`                             # Where the linter scripts live
lntsrc=`cd "$lntdir/../.." 2> /dev/null && pwd`   # Default sub-tree to work upon,
lntsrc="${lntsrc:-$lntdir/../..}/src"             # as short a path as can be
lntsrc=`echo "$lntsrc" | sed "s|^\`pwd\`/||"`

lntlib=`cd "$lntdir/../.." 2> /dev/null && pwd`   # Where the built libraries are to be
lntlib="${lntlib:-$lntdir/../..}/lib"             # looked for, worked out the same way
lntlib=`echo "$lntlib" | sed "s|^\`pwd\`/||"`
lnttmp="${TMPDIR:-/tmp}/linter.$$"
lntfix=''
lntmopt=''                                        # Argument of "-m", if any
lntaopt=''                                        # Whether "-a" was given
lntxopt=''                                        # Whether "-x" was given
lntnam=''

trap 'rm -rf "$lnttmp" "$lnttmp.err" "$lnttmp.new" "$lnttmp.dir"' 0 1 2 3 15

while : ; do
  case "$1" in
    -a) lntaopt='a'; shift ;;                     # Meaning is proper to each script
    -f) lntfix='f'; shift ;;
    -m) lntmopt="$2"; shift 2 ;;                  # Meaning is proper to each script
    -x) lntxopt='x'; shift ;;                     # Meaning is proper to each script
    -h) echo "Usage: `basename \"$0\"` ${lntopts:-[-f] [directory ...]}" ; exit 0 ;;
    -*) echo "`basename \"$0\"`: unknown option \"$1\"" >&2 ; exit 1 ;;
    *)  break ;;
  esac
done

# List the source files to work upon, from the directories given as arguments,
# or from the "src" sub-tree of the distribution when none is given.
#
# Only ".c" and ".h" files are considered. Makefiles are left aside, since
# tabulations are part of their syntax, and the ".y" and ".l" grammar files are
# left aside as well, until the rules that suit them have been settled.

lntfiles ()
{
  if test $# -eq 0 ; then
    if test ! -d "$lntsrc" ; then
      echo "`basename \"$0\"`: cannot find \"$lntsrc\"" >&2
      exit 1
    fi
    set -- "$lntsrc"
  fi
  find "$@" \( -name '*.c' -o -name '*.h' \) -print |
  grep -v -e '/last_resort/' \
          -e '/parser_lh\.h$' -e '/parser_ll\.c$' \
          -e '/parser_ly\.h$' -e '/parser_yy\.c$' |
  sort                                            # Skip the generated parser files,
                                                  # be they shipped or just built
}

# Make sure that the awk of this system can run the given script, since a
# failure would else look like a file with nothing to report.

lntawkchk ()
{
  if ! echo | awk -f "$1" > /dev/null 2> "$lnttmp.err" ; then
    echo "`basename \"$0\"`: this awk cannot run \"$1\":" >&2
    cat "$lnttmp.err" >&2
    exit 1
  fi
}

# Report the outcome, and return a non-zero status when something is left to be
# done, so that a script can serve as a continuous integration check, and so that
# a correcting run can be chained with "git rebase -x" without stopping it.
#
# Hence, a correcting run only fails when something could not be corrected, which
# the caller signals by a non-zero second argument.

lntdone ()
{
  if test "$1" -ne 0 ; then
    if test -n "$lntfix" ; then
      echo "`basename \"$0\"`: $1 $2 corrected"
    else
      echo "`basename \"$0\"`: $1 $2"
    fi
  fi
  if test "${3:-0}" -ne 0 ; then                  # Say so, rather than failing in silence
    echo "`basename \"$0\"`: ${3} ${4:-case(s) left for a human}, marked \"?\" above"
  fi
  if test "$1" -eq 0 && test "${3:-0}" -eq 0 ; then
    echo "`basename \"$0\"`: nothing to report"
  fi
  if test -n "$lntfix" ; then
    test "${3:-0}" -eq 0                          # Only the leftovers matter
  else
    test "$1" -eq 0 && test "${3:-0}" -eq 0       # Anything reported is a failure
  fi
}
