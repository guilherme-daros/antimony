#include "container/FibonacciHeap.hpp"
#include <iostream>

int main() {
  std::cout << "=== FibonacciHeap Example ===\n";

  sb::container::FibonacciHeap<int, 100> heap;

  // Insert elements
  heap.insert(30);
  heap.insert(10);
  heap.insert(20);
  heap.insert(5);

  std::cout << "Initial Heap:\n";
  heap.print();

  std::cout << "Min element: " << heap.top() << "\n";

  // Pop min
  heap.pop();
  std::cout << "After pop():\n";
  heap.print();
  std::cout << "New Min element: " << heap.top() << "\n";

  return 0;
}
