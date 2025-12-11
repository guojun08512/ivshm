#!/bin/bash
RED='\033[1;31m'  # Red color + Bold
NC='\033[0m'       # No Color, reset attributes

# 安装 lcov bc
sudo apt-get update > /dev/null 2>&1
sudo apt install bc -y > /dev/null 2>&1
wget -qO- http://gitlab.sinsegye.com.cn:8082/artifactory/generic-local/toolchains/lcov-1.15.tar.gz | tar xz
(cd lcov-1.15 && sudo make install)
rm -rf lcov-1.15

# 指定项目的构建目录和输出文件
project_build_dir="./build/x64_Debug"
coverage_output_file="coverage.info"
coverage_cleaned_file="coverage.info.cleaned"
coverage_result_file="coverage.info.res"

# 生成覆盖率报告并清理
lcov --directory "$project_build_dir/test/unitest" --directory "$project_build_dir/src" --capture --output-file "$coverage_output_file" > /dev/null 2>&1
lcov --remove "$coverage_output_file" '/usr/*' '*.conan*' '*test*' '*shared*' --output-file "$coverage_cleaned_file" > /dev/null 2>&1

# 列出清理后的覆盖率数据并保存到文件
lcov --list "$coverage_cleaned_file" > "$coverage_result_file"

# 提取总体行覆盖率
line_coverage=$(awk -F'[|%]' '/Total:/ {print $2}' "$coverage_result_file" | tr -d '%')

# 检查行覆盖率是否低于80%
if (( $(bc <<< "$line_coverage < 80") )); then
    echo -e "${RED}行覆盖率低于80%，当前为${line_coverage}%，请考虑增加测试用例。${NC}"
    exit 1
fi
