#ifndef FIREVISION_SERIALIZATION_SERIALIZATION_HPP
#define FIREVISION_SERIALIZATION_SERIALIZATION_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "shared/contracts/contract_metadata.hpp"

namespace firevision::serialization {

using ContractVersion = contracts::ContractVersion;

/**
 * @brief Marker/contract interface for serializable value types.
 */
class Serializable {
public:
    virtual ~Serializable() = default;
    [[nodiscard]] virtual ContractVersion schema_version() const noexcept = 0;
};

/**
 * @brief Abstract serializer interface (no external library dependency).
 */
class Serializer {
public:
    virtual ~Serializer() = default;
    [[nodiscard]] virtual std::vector<std::uint8_t> serialize_bytes(
        const Serializable& obj) const = 0;
};

/**
 * @brief Abstract deserializer interface.
 */
class Deserializer {
public:
    virtual ~Deserializer() = default;
    [[nodiscard]] virtual bool deserialize_bytes(const std::vector<std::uint8_t>& data,
                                                 Serializable& out_obj) const = 0;
};

/**
 * @brief Binary serializer interface for compact deterministic QNX IPC payloads.
 */
class BinarySerializer : public Serializer {
public:
    ~BinarySerializer() override = default;
};

/**
 * @brief JSON serializer interface for non-critical gateway/audit exports.
 */
class JsonSerializer : public Serializer {
public:
    ~JsonSerializer() override = default;
    [[nodiscard]] virtual std::string serialize_json(const Serializable& obj) const = 0;
};

/**
 * @brief Version-aware serializer supporting forward-compatibility checks.
 */
class VersionedSerializer : public Serializer {
public:
    ~VersionedSerializer() override = default;
    [[nodiscard]] virtual ContractVersion supported_version() const noexcept = 0;
    [[nodiscard]] virtual bool is_compatible(ContractVersion version) const noexcept = 0;
};

} // namespace firevision::serialization

#endif // FIREVISION_SERIALIZATION_SERIALIZATION_HPP
