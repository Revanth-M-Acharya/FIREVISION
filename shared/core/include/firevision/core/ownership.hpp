#ifndef FIREVISION_CORE_OWNERSHIP_HPP
#define FIREVISION_CORE_OWNERSHIP_HPP

#include <cstdint>
#include <type_traits>
#include <vector>

namespace firevision::core {

/**
 * @brief Concurrency and reader/writer discipline for every FireVision object (Phase 2.9.6).
 */
enum class AccessPolicy : std::uint8_t {
    ImmutableValue = 0U,          ///< Value type; safe to copy/read concurrently once constructed.
    SingleOwnerThreadConfined = 1U, ///< Owned and accessed on a single owning thread only.
    SingleOwnerMutexGuarded = 2U,   ///< Single owner with internal mutex protecting multi-thread access.
    SingleWriterMultiReader = 3U,   ///< Mutated only by single owner/builder phase; concurrent const reads.
    ConcurrentLockFreeAtomic = 4U   ///< Thread-safe via std::atomic only; no blocking locks.
};

[[nodiscard]] constexpr const char* to_string(AccessPolicy policy) noexcept {
    switch (policy) {
        case AccessPolicy::ImmutableValue: return "ImmutableValue";
        case AccessPolicy::SingleOwnerThreadConfined: return "SingleOwnerThreadConfined";
        case AccessPolicy::SingleOwnerMutexGuarded: return "SingleOwnerMutexGuarded";
        case AccessPolicy::SingleWriterMultiReader: return "SingleWriterMultiReader";
        case AccessPolicy::ConcurrentLockFreeAtomic: return "ConcurrentLockFreeAtomic";
    }
    return "SingleOwnerMutexGuarded";
}

/**
 * @brief Complete ownership & thread-safety descriptor for every mutable FireVision object.
 */
struct OwnershipContract {
    const char* component_name{""};
    const char* owner{""};
    const char* readers{""};
    const char* writers{""};
    const char* lifetime{""};
    const char* thread_affinity{""};
    const char* synchronization{""};
    const char* lock_strategy{""};
    AccessPolicy policy{AccessPolicy::SingleOwnerMutexGuarded};
    bool single_owner_enforced{true};

    [[nodiscard]] constexpr bool is_complete() const noexcept {
        auto non_empty = [](const char* s) constexpr noexcept {
            return s != nullptr && s[0] != '\0';
        };
        return non_empty(component_name) && non_empty(owner) && non_empty(readers) &&
               non_empty(writers) && non_empty(lifetime) && non_empty(thread_affinity) &&
               non_empty(synchronization) && non_empty(lock_strategy) &&
               single_owner_enforced;
    }
};

/**
 * @brief Compile-time helper verifying single-owner non-copyable discipline on mutable managers.
 */
template <typename T>
inline constexpr bool kIsSingleOwnerNonCopyable =
    !std::is_copy_constructible_v<T> && !std::is_copy_assignable_v<T>;

/**
 * @brief Returns the canonical Phase 2.9.6 catalog of every mutable FireVision object contract.
 */
[[nodiscard]] const std::vector<OwnershipContract>& canonical_ownership_catalog() noexcept;

} // namespace firevision::core

#endif // FIREVISION_CORE_OWNERSHIP_HPP
