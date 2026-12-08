#ifndef FIREVISION_DOMAIN_IDS_TYPED_ID_HPP
#define FIREVISION_DOMAIN_IDS_TYPED_ID_HPP

#include <cstddef>
#include <cstdint>
#include <functional>
#include <ostream>
#include <string>

namespace firevision::domain::ids {

/**
 * @brief Strongly typed, immutable, lightweight, comparable, hashable, and printable entity ID.
 * @tparam Tag Phantom tag type distinguishing different entity ID families at compile time.
 */
template <typename Tag>
class TypedId {
public:
    constexpr TypedId() noexcept = default;
    explicit constexpr TypedId(std::uint64_t raw_value) noexcept : value_(raw_value) {}

    [[nodiscard]] constexpr std::uint64_t value() const noexcept {
        return value_;
    }

    [[nodiscard]] constexpr bool is_valid() const noexcept {
        return value_ != 0U;
    }

    [[nodiscard]] constexpr bool operator==(const TypedId& other) const noexcept {
        return value_ == other.value_;
    }

    [[nodiscard]] constexpr bool operator!=(const TypedId& other) const noexcept {
        return value_ != other.value_;
    }

    [[nodiscard]] constexpr bool operator<(const TypedId& other) const noexcept {
        return value_ < other.value_;
    }

    [[nodiscard]] constexpr bool operator<=(const TypedId& other) const noexcept {
        return value_ <= other.value_;
    }

    [[nodiscard]] constexpr bool operator>(const TypedId& other) const noexcept {
        return value_ > other.value_;
    }

    [[nodiscard]] constexpr bool operator>=(const TypedId& other) const noexcept {
        return value_ >= other.value_;
    }

    [[nodiscard]] std::string to_string() const {
        return std::string(Tag::kPrefix) + ":" + std::to_string(value_);
    }

private:
    std::uint64_t value_{0U};
};

template <typename Tag>
inline std::ostream& operator<<(std::ostream& os, const TypedId<Tag>& id) {
    return os << Tag::kPrefix << ':' << id.value();
}

} // namespace firevision::domain::ids

namespace std {

template <typename Tag>
struct hash<firevision::domain::ids::TypedId<Tag>> {
    std::size_t operator()(const firevision::domain::ids::TypedId<Tag>& id) const noexcept {
        return std::hash<std::uint64_t>{}(id.value());
    }
};

} // namespace std

#endif // FIREVISION_DOMAIN_IDS_TYPED_ID_HPP
