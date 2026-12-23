#!/bin/bash

fatal() {
    echo "$0: error occurred, exit"
    exit 1
}

source ci/env_cmake.sh
mkdir -p build
cd build
cmake -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBUILD_SHARED_LIBS=ON ${JOB_CMAKE_FLAGS} .. || fatal # JOB_CMAKE_FLAGS: optional extra options
make -j16 || fatal
