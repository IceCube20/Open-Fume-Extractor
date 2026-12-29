#pragma once
#include <atomic>
#include <stdint.h>
#if defined(_MSC_VER)
#define __ATOMIC_RELAXED std::memory_order_relaxed
#define __ATOMIC_ACQUIRE std::memory_order_acquire
#define __ATOMIC_RELEASE std::memory_order_release
#define __ATOMIC_SEQ_CST std::memory_order_seq_cst
#define __atomic_load_n(p, order) std::atomic_ref<uint32_t>(*const_cast<uint32_t*>(p)).load(order)
#define __atomic_store_n(p, value, order) std::atomic_ref<uint32_t>(*(p)).store(value, order)
#define __atomic_exchange_n(p, value, order) std::atomic_ref<uint32_t>(*(p)).exchange(value, order)
#define __atomic_thread_fence(order) std::atomic_thread_fence(order)
#define __atomic_always_lock_free(size, ptr) std::atomic<uint32_t>::is_always_lock_free
#endif
