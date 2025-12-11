#!/bin/bash

set -e
FILE="compile_commands.json"

if [[ ! -f $FILE ]]; then
    RED='\033[0;31m'
    NC='\033[0m' # No Color

    echo -e "\n${RED}==================================================================${NC}"
    echo -e "${RED} ERROR: The file ./compile_commands.json does not exist!${NC}"
    echo -e "${RED}==================================================================${NC}\n"

    echo "Please run the following command to create it:"
    echo -e "\n  ${RED}./build.sh${NC}\n"

    echo -e "${RED}==================================================================${NC}"
    exit -1
fi

list="include src example test"
run-clang-tidy -header-filter='/home/sinsegye/workspace/apps/include/.*' -p . -j $(($(nproc) / 2 + 1)) $list

# run-clang-tidy -j $(($(nproc)/2+1)) -p build/clang -clang-tidy-binary=clang-tidy-10 -header-filter=framework,samples,vulkan_samples -checks=-*,google-*,-google-runtime-references -quiet framework/* samples/* vulkan_samples/* tests/*
