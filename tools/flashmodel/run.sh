#!/usr/bin/env sh
set -eu
c++ -std=c++17 -Wall -Wextra -Wpedantic -O2 \
  flash_model_device.cpp flash_model_plan.cpp flash_model_tests.cpp -o flash_model_tests
./flash_model_tests
