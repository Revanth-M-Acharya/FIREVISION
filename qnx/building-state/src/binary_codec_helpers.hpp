#ifndef FIREVISION_BUILDING_STATE_BINARY_CODEC_HELPERS_HPP
#define FIREVISION_BUILDING_STATE_BINARY_CODEC_HELPERS_HPP

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

namespace firevision::building_state::detail {

template <typename T>
inline void copy_vector_bounded(std::vector<T>& dst, const std::vector<T>& src) {
    dst.clear();
    const std::size_t n = src.size();
    constexpr std::size_t kMaxSafeCount =
        static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max()) / sizeof(T);
    if (n == 0U || n > kMaxSafeCount) {
        return;
    }
    dst.reserve(n);
    for (std::size_t i = 0U; i < n; ++i) {
        dst.push_back(src[i]);
    }
}

template <typename T>
inline void append_pod(std::vector<std::uint8_t>& out, const T& value) {
    const auto* raw = reinterpret_cast<const std::uint8_t*>(&value);
    out.insert(out.end(), raw, raw + sizeof(T));
}

inline bool append_bounded_string(std::vector<std::uint8_t>& out,
                                  const std::string& str,
                                  std::size_t max_bytes) {
    if (str.size() > max_bytes) {
        return false;
    }
    const auto len = static_cast<std::uint32_t>(str.size());
    append_pod(out, len);
    out.insert(out.end(), str.begin(), str.end());
    return true;
}

template <typename T>
inline bool read_pod(const std::vector<std::uint8_t>& data, std::size_t& offset, T& out) {
    if (offset + sizeof(T) > data.size()) {
        return false;
    }
    std::memcpy(&out, data.data() + offset, sizeof(T));
    offset += sizeof(T);
    return true;
}

inline bool read_bounded_string(const std::vector<std::uint8_t>& data,
                                std::size_t& offset,
                                std::string& out,
                                std::size_t max_bytes) {
    std::uint32_t len = 0U;
    if (!read_pod(data, offset, len)) {
        return false;
    }
    if (static_cast<std::size_t>(len) > max_bytes ||
        offset + static_cast<std::size_t>(len) > data.size()) {
        return false;
    }
    out.assign(reinterpret_cast<const char*>(data.data() + offset), static_cast<std::size_t>(len));
    offset += static_cast<std::size_t>(len);
    return true;
}

} // namespace firevision::building_state::detail

#endif // FIREVISION_BUILDING_STATE_BINARY_CODEC_HELPERS_HPP
