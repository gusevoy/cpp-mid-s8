#!/bin/bash
clang++-20 -O2 -g -o perf_test tests/tests_data/perf_example.cpp
perf record -g ./perf_test
perf report
