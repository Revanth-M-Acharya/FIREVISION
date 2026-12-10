#if defined(__QNXNTO__) && !defined(_QNX_SOURCE)
#define _QNX_SOURCE
#endif
#if !defined(__APPLE__)
#if !defined(_POSIX_C_SOURCE) || (_POSIX_C_SOURCE < 200809L)
#undef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#if !defined(_XOPEN_SOURCE) || (_XOPEN_SOURCE < 700)
#undef _XOPEN_SOURCE
#define _XOPEN_SOURCE 700
#endif
#endif

#include "firevision/diagnostics/profiler.hpp"

#include <algorithm>
#include <cstdlib>
#include <iomanip>
#include <new>
#include <sstream>
#include <sys/resource.h>
#include <sys/time.h>

#if defined(__APPLE__)
#include <mach/mach.h>
#endif

namespace {

std::atomic<std::uint64_t> g_total_allocations{0U};
std::atomic<std::uint64_t> g_total_deallocations{0U};
std::atomic<std::uint64_t> g_total_allocated_bytes{0U};

thread_local std::uint64_t tl_allocations = 0U;
thread_local std::uint64_t tl_allocated_bytes = 0U;

void record_alloc(std::size_t bytes) noexcept {
    g_total_allocations.fetch_add(1ULL, std::memory_order_relaxed);
    g_total_allocated_bytes.fetch_add(static_cast<std::uint64_t>(bytes), std::memory_order_relaxed);
    ++tl_allocations;
    tl_allocated_bytes += static_cast<std::uint64_t>(bytes);
}

void record_free() noexcept {
    g_total_deallocations.fetch_add(1ULL, std::memory_order_relaxed);
}

} // namespace

// Standard replaceable global allocation operators for deterministic Allocation Count measurement.
void* operator new(std::size_t size) {
    const std::size_t actual = (size == 0U) ? 1U : size;
    void* ptr = std::malloc(actual);
    if (ptr == nullptr) {
        throw std::bad_alloc();
    }
    record_alloc(actual);
    return ptr;
}

void* operator new[](std::size_t size) {
    return ::operator new(size);
}

void operator delete(void* ptr) noexcept {
    if (ptr != nullptr) {
        record_free();
        std::free(ptr);
    }
}

void operator delete[](void* ptr) noexcept {
    ::operator delete(ptr);
}

void operator delete(void* ptr, std::size_t /*size*/) noexcept {
    ::operator delete(ptr);
}

void operator delete[](void* ptr, std::size_t /*size*/) noexcept {
    ::operator delete(ptr);
}

namespace firevision::diagnostics {

namespace {

[[nodiscard]] time::Duration timeval_to_duration(const struct timeval& tv) noexcept {
    const std::int64_t ns =
        (static_cast<std::int64_t>(tv.tv_sec) * 1000000000LL) +
        (static_cast<std::int64_t>(tv.tv_usec) * 1000LL);
    return time::Duration::from_nanoseconds(ns);
}

[[nodiscard]] time::Duration percentile_sorted(const std::vector<std::int64_t>& sorted_ns,
                                             double pct) noexcept {
    if (sorted_ns.empty()) {
        return time::Duration{};
    }
    const double idx_f = pct * static_cast<double>(sorted_ns.size() - 1U);
    const std::size_t idx = std::min(sorted_ns.size() - 1U, static_cast<std::size_t>(idx_f));
    return time::Duration::from_nanoseconds(sorted_ns[idx]);
}

} // namespace

std::string ProfileReport::to_text_report() const {
    std::ostringstream oss;
    oss << "=== FireVision Phase 2.9.7 Performance Profile Report ===\n";
    oss << "Memory: current_rss=" << memory_end.current_rss_bytes
        << " B, peak_rss=" << memory_end.peak_rss_bytes
        << " B, total_allocs=" << memory_end.total_allocations
        << ", total_deallocs=" << memory_end.total_deallocations
        << ", live_allocs=" << memory_end.live_allocations
        << ", total_alloc_bytes=" << memory_end.total_allocated_bytes << " B\n";
    oss << "CPU: user=" << cpu_total.user_time.nanoseconds() / 1000LL
        << " us, system=" << cpu_total.system_time.nanoseconds() / 1000LL
        << " us, total=" << cpu_total.total_cpu_time().nanoseconds() / 1000LL << " us\n";
    for (const auto& cat : categories) {
        if (cat.count == 0U) {
            continue;
        }
        oss << "  [" << to_string(cat.category) << "] count=" << cat.count
            << " min=" << cat.min_latency.nanoseconds() << "ns"
            << " mean=" << cat.mean_latency.nanoseconds() << "ns"
            << " p50=" << cat.p50_latency.nanoseconds() << "ns"
            << " p95=" << cat.p95_latency.nanoseconds() << "ns"
            << " p99=" << cat.p99_latency.nanoseconds() << "ns"
            << " max=" << cat.max_latency.nanoseconds() << "ns"
            << " cpu=" << cat.total_cpu_time.nanoseconds() << "ns"
            << " allocs=" << cat.total_allocations
            << " alloc_bytes=" << cat.total_allocated_bytes << "B\n";
    }
    return oss.str();
}

PerformanceProfiler::PerformanceProfiler(std::size_t max_samples,
                                         const time::TimeProvider* time_provider)
    : max_samples_(max_samples > 0U ? max_samples : kDefaultMaxProfileSamples),
      time_provider_(time_provider) {}

void PerformanceProfiler::set_enabled(bool enabled) noexcept {
    enabled_.store(enabled, std::memory_order_release);
}

bool PerformanceProfiler::is_enabled() const noexcept {
    return enabled_.load(std::memory_order_acquire);
}

void PerformanceProfiler::record(ProfileSample sample) {
    if (!enabled_.load(std::memory_order_acquire)) {
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (samples_.size() >= max_samples_) {
        // Drop oldest sample once bounded capacity reached without reallocation churn
        samples_.erase(samples_.begin());
    }
    samples_.push_back(std::move(sample));
}

void PerformanceProfiler::reset() {
    std::lock_guard<std::mutex> lock(mutex_);
    samples_.clear();
}

std::size_t PerformanceProfiler::sample_count() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return samples_.size();
}

CategorySummary PerformanceProfiler::summarize(ProfileCategory category) const {
    CategorySummary sum;
    sum.category = category;

    std::vector<std::int64_t> latencies_ns;
    std::int64_t sum_ns = 0;
    std::int64_t sum_cpu = 0;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& s : samples_) {
            if (s.category != category) {
                continue;
            }
            const std::int64_t w = std::max<std::int64_t>(0, s.wall_latency.nanoseconds());
            latencies_ns.push_back(w);
            sum_ns += w;
            sum_cpu += std::max<std::int64_t>(0, s.cpu_time.nanoseconds());
            sum.total_allocations += s.allocation_count;
            sum.total_allocated_bytes += s.allocated_bytes;
        }
    }

    if (latencies_ns.empty()) {
        return sum;
    }

    std::sort(latencies_ns.begin(), latencies_ns.end());
    sum.count = static_cast<std::uint64_t>(latencies_ns.size());
    sum.min_latency = time::Duration::from_nanoseconds(latencies_ns.front());
    sum.max_latency = time::Duration::from_nanoseconds(latencies_ns.back());
    sum.total_latency = time::Duration::from_nanoseconds(sum_ns);
    sum.mean_latency =
        time::Duration::from_nanoseconds(sum_ns / static_cast<std::int64_t>(sum.count));
    sum.p50_latency = percentile_sorted(latencies_ns, 0.50);
    sum.p95_latency = percentile_sorted(latencies_ns, 0.95);
    sum.p99_latency = percentile_sorted(latencies_ns, 0.99);
    sum.total_cpu_time = time::Duration::from_nanoseconds(sum_cpu);
    return sum;
}

ProfileReport PerformanceProfiler::generate_report() const {
    const time::TimeProvider& tp = (time_provider_ != nullptr) ? *time_provider_ : default_tp_;
    ProfileReport rep;
    rep.generated_at = tp.system_clock().now();
    rep.memory_end = capture_memory_sample();
    rep.cpu_total = capture_cpu_sample();

    for (const ProfileCategory cat : {ProfileCategory::Latency,
                                      ProfileCategory::QueryTime,
                                      ProfileCategory::SerializationTime,
                                      ProfileCategory::ImportTime,
                                      ProfileCategory::SnapshotTime,
                                      ProfileCategory::DeltaTime,
                                      ProfileCategory::EventDispatchTime}) {
        rep.categories.push_back(summarize(cat));
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        const std::size_t keep = std::min<std::size_t>(samples_.size(), 32U);
        rep.recent_samples.assign(
            samples_.end() - static_cast<std::ptrdiff_t>(keep), samples_.end());
    }
    return rep;
}

MemorySample PerformanceProfiler::capture_memory_sample() noexcept {
    MemorySample out;
    out.total_allocations = g_total_allocations.load(std::memory_order_relaxed);
    out.total_deallocations = g_total_deallocations.load(std::memory_order_relaxed);
    out.live_allocations =
        static_cast<std::int64_t>(out.total_allocations) -
        static_cast<std::int64_t>(out.total_deallocations);
    out.total_allocated_bytes = g_total_allocated_bytes.load(std::memory_order_relaxed);

    struct rusage ru{};
    if (::getrusage(RUSAGE_SELF, &ru) == 0) {
#if defined(__APPLE__)
        out.peak_rss_bytes = static_cast<std::uint64_t>(ru.ru_maxrss);
#else
        out.peak_rss_bytes = static_cast<std::uint64_t>(ru.ru_maxrss) * 1024ULL;
#endif
    }

#if defined(__APPLE__)
    mach_task_basic_info info{};
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    if (::task_info(mach_task_self(), MACH_TASK_BASIC_INFO,
                    reinterpret_cast<task_info_t>(&info), &count) == KERN_SUCCESS) {
        out.current_rss_bytes = static_cast<std::uint64_t>(info.resident_size);
    }
#else
    out.current_rss_bytes = out.peak_rss_bytes;
#endif
    return out;
}

CpuSample PerformanceProfiler::capture_cpu_sample() noexcept {
    CpuSample out;
    struct rusage ru{};
    if (::getrusage(RUSAGE_SELF, &ru) == 0) {
        out.user_time = timeval_to_duration(ru.ru_utime);
        out.system_time = timeval_to_duration(ru.ru_stime);
    }
    return out;
}

std::uint64_t PerformanceProfiler::thread_allocation_count() noexcept {
    return tl_allocations;
}

std::uint64_t PerformanceProfiler::thread_allocated_bytes() noexcept {
    return tl_allocated_bytes;
}

ScopedProfile::ScopedProfile(PerformanceProfiler& profiler,
                             ProfileCategory category,
                             std::string operation_name)
    : profiler_(profiler),
      category_(category),
      operation_name_(std::move(operation_name)),
      active_(profiler.is_enabled()) {
    if (active_) {
        const time::SteadyClock clk;
        start_wall_ = clk.now();
        start_cpu_ = PerformanceProfiler::capture_cpu_sample();
        start_mem_ = PerformanceProfiler::capture_memory_sample();
        start_thread_allocs_ = PerformanceProfiler::thread_allocation_count();
        start_thread_bytes_ = PerformanceProfiler::thread_allocated_bytes();
    }
}

ScopedProfile::~ScopedProfile() {
    stop();
}

void ScopedProfile::stop() noexcept {
    if (!active_) {
        return;
    }
    active_ = false;
    try {
        const time::SteadyClock clk;
        const time::Timestamp end_wall = clk.now();
        const CpuSample end_cpu = PerformanceProfiler::capture_cpu_sample();
        const MemorySample end_mem = PerformanceProfiler::capture_memory_sample();
        const std::uint64_t end_allocs = PerformanceProfiler::thread_allocation_count();
        const std::uint64_t end_bytes = PerformanceProfiler::thread_allocated_bytes();

        ProfileSample sample;
        sample.category = category_;
        sample.operation_name = std::move(operation_name_);
        sample.wall_latency = end_wall.elapsed_since(start_wall_);
        sample.cpu_time = time::Duration::from_nanoseconds(
            end_cpu.total_cpu_time().nanoseconds() - start_cpu_.total_cpu_time().nanoseconds());
        sample.allocation_count = end_allocs - start_thread_allocs_;
        sample.allocated_bytes = end_bytes - start_thread_bytes_;
        sample.rss_delta_bytes =
            static_cast<std::int64_t>(end_mem.current_rss_bytes) -
            static_cast<std::int64_t>(start_mem_.current_rss_bytes);
        profiler_.record(std::move(sample));
    } catch (...) {
        // Destructor safety: never throw from RAII profiler scope exit.
    }
}

} // namespace firevision::diagnostics
