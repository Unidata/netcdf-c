#!/bin/sh

if test "x$srcdir" = x ; then srcdir=`pwd`; fi
. ../test_common.sh

. "$srcdir/test_nczarr.sh"

set -e

s3isolate "testdir_write_after_sync"
THISDIR=`pwd`
cd $ISOPATH

# This shell script runs test_write_after_sync, because one of its
# variables uses a filter and test_nczarr.sh sets the plugin path.

${execdir}/test_write_after_sync
