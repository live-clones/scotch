#! /bin/sh
# Copyright 2026 IPB, Universite de Bordeaux, INRIA & CNRS
#
# This software is governed by the CeCILL-C license under French law
# and abiding by the rules of distribution of free software. You can
# use, modify and/or redistribute the software under the terms of the
# CeCILL-C license as circulated by CEA, CNRS and INRIA at the following
# URL: "http://www.cecill.info".
#
# This script commits, one commit per file, the ".c" and ".h" files that the
# other linter scripts have modified.
#
# It is deliberately not called by "linter.sh", so that the corrections can be
# reviewed before they are committed.
#
# As a safety net, a file is only committed when the change it carries is exactly
# the change that the linter itself makes: the version of the file held in the
# last commit is linted in a scratch directory, and committed only if the outcome
# is the file as it now stands. Work in progress therefore cannot be swept into a
# style commit by mistake, whatever rule the correction comes from.
#
# A purge of the copyright years, which "linter_copyright.sh" only does when it is
# asked to, counts as a linter change as well: it is tried in turn when the plain
# passes do not account for what the file carries.
#
# A change that a human settled, such as a mistyped cartouche date or a comment
# that the linter leaves alone, is not a change that the linter makes, so such a
# file is reported and left alone. "-a" commits it all the same, the safety net
# being then the reading of the diff.
#
# The repository may hold work in progress, staged or not. Each file is committed
# by its own path, so that what is staged for the other ones stays staged and
# uncommitted.
#
# Usage: linter_commit.sh [-a] [-f] [-m message] [directory ...]
#          -a         : commit any change, not only the ones the linter makes
#          -f         : commit, instead of only listing what would be committed
#          -m message : commit message, "Style fix" by default

lntopts='[-a] [-f] [-m message] [directory ...]'  # Argument list, for \"-h\"

. "`dirname \"$0\"`/linter_common.sh"

lntmsg="${lntmopt:-Style fix}"                    # Here, "-m" gives the commit message
lntany="$lntaopt"                                 # Here, "-a" commits any change

git rev-parse --git-dir > /dev/null 2>&1 || {
  echo "linter_commit.sh: not in a git repository" >&2
  exit 1 ; }

lnttop=`git rev-parse --show-toplevel` || exit 1  # Paths are given relative to the root of
if test -z "$lnttop" ; then                       # the repository, so that the script runs
  echo "linter_commit.sh: cannot find the root of the repository" >&2
  exit 1                                          # from any directory of it
fi

if test $# -eq 0 ; then                           # Same default sub-tree as the other scripts
  if test ! -d "$lntsrc" ; then
    echo "linter_commit.sh: cannot find \"$lntsrc\"" >&2
    exit 1
  fi
  set -- "$lntsrc"
fi

# Lint, in a scratch directory, the version of the given file held in the last
# commit, and say whether the outcome is the file as it now stands. The passes are
# the correcting ones, in the order in which "linter.sh" runs them. The second
# argument holds the options to add to the copyright pass, which is the only one
# that has a correction to be asked for.

lntlint ()
{
  rm -rf "$lnttmp.dir"
  mkdir -p "$lnttmp.dir" || return 1
  lntbas=`basename "$1"`
  git -C "$lnttop" show "HEAD:$1" > "$lnttmp.dir/$lntbas" 2> /dev/null || return 1

  for lntpas in tabs spaces parentheses comment_begin comment_end backslash copyright ; do
    test -f "$lntdir/linter_$lntpas.sh" || continue
    if test "$lntpas" = 'copyright' ; then
      "$lntdir/linter_$lntpas.sh" -f $2 "$lnttmp.dir/$lntbas" > /dev/null 2>&1
    else
      "$lntdir/linter_$lntpas.sh" -f "$lnttmp.dir/$lntbas" > /dev/null 2>&1
    fi
  done

  cmp -s "$lnttmp.dir/$lntbas" "$lnttop/$1"
}

# Whether the change that the given file carries is a change that the linter makes.
# A purge of the copyright years is one of them, and it has to be asked for, so it
# is tried in turn when the plain passes do not account for the change.

lntislint ()
{
  lntlint "$1" '' && return 0
  lntlint "$1" '-x'
}

lntnbr=0                                          # Number of files committed
lntskp=0                                          # Number of files left alone

for lntnam in `git diff --name-only HEAD -- "$@" |
               grep '\.[ch]$' | grep -v '/last_resort/' | sort` ; do

  if test -z "$lntany" && ! lntislint "$lntnam" ; then
    echo "? $lntnam does not carry a linter change, left alone" >&2
    lntskp=`expr $lntskp + 1`
    continue
  fi

  if test -n "`git -C \"$lnttop\" diff --cached --name-only -- \"$lntnam\"`" ; then
    echo "? $lntnam was already staged; its changes go in this commit" >&2
  fi

  echo "`git -C \"$lnttop\" diff --numstat HEAD -- \"$lntnam\" | awk '{ print $1 }'`	$lntnam"
  lntnbr=`expr $lntnbr + 1`

  test -z "$lntfix" && continue

  git -C "$lnttop" commit -q -m "$lntmsg" -- "$lntnam" || exit 1 # By path, so as to leave
done                                                             # the other files staged

if test "$lntskp" -gt 0 ; then
  echo "linter_commit.sh: $lntskp file(s) left alone, not carrying a linter change;"
  echo "linter_commit.sh: read their diff and use -a to commit them all the same"
fi
if test -n "$lntfix" ; then
  echo "linter_commit.sh: $lntnbr file(s) committed as \"$lntmsg\""
else
  echo "linter_commit.sh: $lntnbr file(s) to commit as \"$lntmsg\"; use -f to do it"
fi
test "$lntskp" -eq 0
