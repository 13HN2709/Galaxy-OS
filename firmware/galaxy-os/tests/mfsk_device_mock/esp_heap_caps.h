#pragma once
#include <cstddef>
#include <cstdint>
constexpr uint32_t MALLOC_CAP_INTERNAL=1,MALLOC_CAP_8BIT=2;
namespace mock_device { inline size_t heapFree=160000,heapLargest=100000; }
inline size_t heap_caps_get_free_size(uint32_t){return mock_device::heapFree;}
inline size_t heap_caps_get_largest_free_block(uint32_t){return mock_device::heapLargest;}
