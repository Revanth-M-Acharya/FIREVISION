#ifndef FIREVISION_DIAGNOSTICS_PROFILER_HPP
#define FIREVISION_DIAGNOSTICS_PROFILER_HPP

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include "firevision/time/time.hpp"

namespace firevision::diagnostics {

inline constexpr std::size_t kDefaultMaxProfileSamples = 8192U;

enum class ProfileCategory : std::uint8_t {
    Latency = 0U,
    QueryTime = 1U,
    SerializationTime = 2U,
    ImportTime = 3U,
    SnapshotTime = 4U,
    DeltaTime = 5U,
    EventDispatchTime = 6U
};

[[nodiscard]] constexpr const char* to_string(ProfileCategory category) noexcept {
    switch (category) {
        case ProfileCategory::Latency: return "Latency";
        case ProfileCategory::QueryTime: return "QueryTime";
        case ProfileCategory::SerializationTime: return "SerializationTime";
        case ProfileCategory::ImportTime: return "ImportTime";
        case ProfileCategory::SnapshotTime: return "SnapshotTime";
        case ProfileCategory::DeltaTime: return "DeltaTime";
        case ProfileCategory::EventDispatchTime: return "EventDispatchTime";
    }
    return "Latency";
}

struct MemorySample {
    std::uint64_t current_rss_bytes{0U};
    std::uint64_t peak_rss_bytes{0U};
    std::uint64_t total_allocations{0U};
    std::uint64_t total_deallocations{0U};
    std::int64_t live_allocations{0};
    std::uint64_t total_allocated_bytes{0U};
};

struct CpuSample {
    time::Duration user_time{};
    time::Duration system_time{};

    [[nodiscard]] constexpr time::Duration total_cpu_time() const noexcept {
        return time::Duration::from_nanoseconds(
            user_time.nanoseconds() + system_time.nanoseconds());
    }
};

struct ProfileSample {
    ProfileCategory category{ProfileCategory::Latency};
    std::string operation_name{};
    time::Duration wall_latency{};
    time::Duration cpu_time{};
    std::uint64_t allocation_count{0U};
    std::uint64_t allocated_bytes{0U};
    std::int64_t rss_delta_bytes{0};
};

struct CategorySummary {
    ProfileCategory category{ProfileCategory::Latency};
    std::uint64_t count{0U};
    time::Duration min_latency{};
    time::Duration max_latency{};
    time::Duration total_latency{};
    time::Duration mean_latency{};
    time::Duration p50_latency{};
    time::Duration p95_latency{};
    time::Duration p99_latency{};
    time::Duration total_cpu_time{};
    std::uint64_t total_allocations{0U};
    std::uint64_t total_allocated_bytes{0U};
};

struct ProfileReport {
    time::Timestamp generated_at{};
    MemorySample memory_end{};
    CpuSample cpu_total{};
    std::vector<CategorySummary> categories{};
    std::vector<ProfileSample> recent_samples{};

    [[nodiscard]] std::string to_text_report() const;
};

/**
 * @brief Measurement-only performance profiler capturing wall latency, process CPU time,
 *        RSS memory, allocation counts, and subsystem operation timings cleanly on QNX/POSIX.
 */
class PerformanceProfiler final {
public:
    explicit PerformanceProfiler(std::size_t max_samples = kDefaultMaxProfileSamples,
                                 const time::TimeProvider* time_provider = nullptr);

    PerformanceProfiler(const PerformanceProfiler&) = delete;
    PerformanceProfiler& operator=(const PerformanceProfiler&) = delete;

    void set_enabled(bool enabled) noexcept;
    [[nodiscard]] bool is_enabled() const noexcept;

    void record(ProfileSample sample);
    void reset();

    [[nodiscard]] CategorySummary summarize(ProfileCategory category) const;
    [[nodiscard]] ProfileReport generate_report() const;
    [[nodiscard]] std::size_t sample_count() const noexcept;

    // Static measurement probes (safe to call from any thread)
    [[nodiscard]] static MemorySample capture_memory_sample() noexcept;
    [[nodiscard]] static CpuSample capture_cpu_sample() noexcept;
    [[nodiscard]] static std::uint64_t thread_allocation_count() noexcept;
    [[nodiscard]] static std::uint64_t thread_allocated_bytes() noexcept;

private:
    const std::size_t max_samples_;
    const time::TimeProvider* time_provider_{nullptr};
    std::atomic<bool> enabled_{true};
    mutable std::mutex mutex_{};
    std::vector<ProfileSample> samples_{};
    time::DefaultTimeProvider default_tp_{};
};

/**
 * @brief RAII scope timer measuring wall latency, CPU time, RSS delta, and thread allocations.
 */
class ScopedProfile final {
public:
    ScopedProfile(PerformanceProfiler& profiler,
                  ProfileCategory category,
                  std::string operation_name);
    ~ScopedProfile();

    ScopedProfile(const ScopedProfile&) = delete;
    ScopedProfile& operator=(const ScopedProfile&) = delete;

    void stop() noexcept;

private:
    PerformanceProfiler& profiler_;
    ProfileCategory category_;
    std::string operation_name_;
    bool active_{false};
    time::Timestamp start_wall_{};
    CpuSample start_cpu_{};
    MemorySample start_mem_{};
    std::uint64_t start_thread_allocs_{0U};
    std::uint64_t start_thread_bytes_{0U};
};

} // namespace firevision::diagnostics

#endif // FIREVISION_DIAGNOSTICS_PROFILER_HPP
