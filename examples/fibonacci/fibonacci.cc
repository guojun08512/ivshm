#include <chrono>
#include <iostream>

auto Fibonacci(int num) -> int {  // NOLINT
  if (num <= 1) return num;
  return Fibonacci(num - 1) + Fibonacci(num - 2);  // NOLINT
}

auto main() -> int {
  auto start_time = std::chrono::high_resolution_clock::now();

  // 执行大量的加法运算
  const long long result = 1000000;
  Fibonacci(result);
  auto end_time = std::chrono::high_resolution_clock::now();
  auto elapsed_time = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time).count();
  std::cout << "执行大量加法运算耗时: " << elapsed_time << " 毫秒" << std::endl;

  return 0;
}