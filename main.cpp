#include "allocator.hpp"
#include <iostream>
#include <string>
#include <map>

int main() {
    std::size_t poolSize;
    std::cin >> poolSize;
    
    TLSFAllocator allocator(poolSize);
    
    int numOperations;
    std::cin >> numOperations;
    
    std::map<int, void*> allocations;
    
    for (int i = 0; i < numOperations; i++) {
        std::string operation;
        std::cin >> operation;
        
        if (operation == "allocate") {
            std::size_t size;
            int id;
            std::cin >> size >> id;
            void* ptr = allocator.allocate(size);
            allocations[id] = ptr;
            if (ptr) {
                std::cout << "allocate success " << id << std::endl;
            } else {
                std::cout << "allocate fail " << id << std::endl;
            }
        } else if (operation == "deallocate") {
            int id;
            std::cin >> id;
            if (allocations.find(id) != allocations.end()) {
                allocator.deallocate(allocations[id]);
                allocations.erase(id);
                std::cout << "deallocate success " << id << std::endl;
            } else {
                std::cout << "deallocate fail " << id << std::endl;
            }
        } else if (operation == "getMaxAvailableBlockSize") {
            std::size_t maxSize = allocator.getMaxAvailableBlockSize();
            std::cout << "maxAvailable " << maxSize << std::endl;
        }
    }
    
    return 0;
}
