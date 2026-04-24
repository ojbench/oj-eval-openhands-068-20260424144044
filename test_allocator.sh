#!/bin/bash
# Comprehensive test of TLSF allocator

echo "=== Test 1: Basic allocation and deallocation ==="
echo -e "1024\n5\nallocate 100 1\nallocate 200 2\ndeallocate 1\ngetMaxAvailableBlockSize\nallocate 50 3" | ./code

echo -e "\n=== Test 2: Multiple allocations ==="
echo -e "2048\n10\nallocate 64 1\nallocate 128 2\nallocate 256 3\nallocate 512 4\ngetMaxAvailableBlockSize\ndeallocate 2\ndeallocate 4\ngetMaxAvailableBlockSize\nallocate 100 5\ngetMaxAvailableBlockSize" | ./code

echo -e "\n=== Test 3: Edge cases ==="
echo -e "512\n6\nallocate 400 1\ngetMaxAvailableBlockSize\nallocate 50 2\ngetMaxAvailableBlockSize\nallocate 10 3\ngetMaxAvailableBlockSize" | ./code

echo -e "\n=== Test 4: Deallocation and reallocation ==="
echo -e "1024\n8\nallocate 100 1\nallocate 100 2\nallocate 100 3\ndeallocate 2\nallocate 80 4\ngetMaxAvailableBlockSize\ndeallocate 1\ngetMaxAvailableBlockSize" | ./code

echo -e "\n=== All tests completed ==="
