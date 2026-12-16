#! /bin/sed -f
# Copyright 2026 IPB, Universite de Bordeaux, INRIA & CNRS
#
# Scotch style: remove the excessive padding that aligns the opening parenthesis
# of a "return" with that of the preceding statement, whenever the closing
# parenthesis of the un-padded form would fall before that opening parenthesis.
# A "return" whose parenthesis is padded to column N can only keep its padding
# when its expression is at least N - 2 characters long.
s/^\([ \t]*\)return \{4\}(\(.\{1\}\));/\1return (\2);/
s/^\([ \t]*\)return \{5\}(\(.\{1,2\}\));/\1return (\2);/
s/^\([ \t]*\)return \{6\}(\(.\{1,3\}\));/\1return (\2);/
s/^\([ \t]*\)return \{7\}(\(.\{1,4\}\));/\1return (\2);/
s/^\([ \t]*\)return \{8\}(\(.\{1,5\}\));/\1return (\2);/
s/^\([ \t]*\)return \{9\}(\(.\{1,6\}\));/\1return (\2);/
s/^\([ \t]*\)return \{10\}(\(.\{1,7\}\));/\1return (\2);/
s/^\([ \t]*\)return \{11\}(\(.\{1,8\}\));/\1return (\2);/
s/^\([ \t]*\)return \{12\}(\(.\{1,9\}\));/\1return (\2);/
