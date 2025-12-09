#!/bin/bash
clang++-20 -fsanitize=address -g -o leak_test tests/tests_data/leak_example.cpp
./leak_test
