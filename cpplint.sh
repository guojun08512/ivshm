command -v cpplint >/dev/null 2>&1
if [ "$?" -ne 0 ]; then
  echo 'cpplint is not installed, please use the following command:'
  echo -e '\n\n\tpip3 install cpplint\n\n'
  exit 1
fi

echo -e "\033[32m cpplint running... \033[0m"
# TODO(dash):  Wait until all codes are processed, change to 'cpplint --quiet --recursive *'

list=("include" "src" "example" "test")

for value in ${list[@]}
do
  echo $value
  cpplint --quiet --recursive $value
  if [ $? -ne 0 ]; then
    echo -e "\033[32m cpplint failed :( \033[0m"
    exit 1
  fi
done
find . \( \( -name \*.cc -o -name \*.h \) -a ! -iname \*benchmark\* \)  -a ! -path './include/ivshm_platform/win/**' -a ! -path './include/ivshm_interface/common/*' -a ! -path './include/ivshm_interface/utility/*' -a ! -path './build/*' -a ! -path './install/*' -a ! -path './ivshm_platform/win/*' -print0 | xargs -0 -n 1 clang-format --Werror -n --verbose

echo -e "\033[32m ========================================================== \033[0m"
echo -e "\033[32m        Congratulations!!! cpplint all codes passed :) \033[0m"
echo -e "\033[32m ========================================================== \033[0m"
