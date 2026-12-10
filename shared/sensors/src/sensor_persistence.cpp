#include "firevision/sensors/sensor_persistence.hpp"

#include <atomic>
#include <fstream>
#include <string>

#include "firevision/sensors/sensor_serialization.hpp"

namespace firevision::sensors {

SensorRegistryFileStore::SensorRegistryFileStore(std::size_t max_bytes)
    : max_bytes_(max_bytes == 0U ? kDefaultMaxSensorSnapshotBytes : max_bytes) {}

core::Status SensorRegistryFileStore::save(
    const std::filesystem::path& file_path,
    const std::vector<UniversalSensorDescriptor>& descriptors) const {
    if (file_path.empty()) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Sensor snapshot path must be non-empty");
    }
    const std::vector<std::uint8_t> bytes = SensorBinaryCodec::serialize_registry_snapshot(descriptors);
    if (bytes.empty() || bytes.size() > max_bytes_) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Serialized sensor snapshot exceeds max_bytes");
    }

    std::error_code ec;
    const std::filesystem::path parent = file_path.parent_path();
    if (!parent.empty()) {
        (void)std::filesystem::create_directories(parent, ec);
    }

    static std::atomic<std::uint64_t> tmp_seq{0U};
    std::filesystem::path tmp_path = file_path;
    tmp_path += ".tmp." + std::to_string(tmp_seq.fetch_add(1U, std::memory_order_relaxed));
    {
        std::ofstream ofs(tmp_path, std::ios::binary | std::ios::trunc);
        if (!ofs.is_open()) {
            return core::Status::failure(core::ErrorCode::InternalError,
                                         "Failed to open temp sensor snapshot file: " +
                                             tmp_path.generic_string());
        }
        ofs.write(reinterpret_cast<const char*>(bytes.data()),
                  static_cast<std::streamsize>(bytes.size()));
        ofs.flush();
        if (!ofs.good()) {
            ofs.close();
            (void)std::filesystem::remove(tmp_path, ec);
            return core::Status::failure(core::ErrorCode::InternalError,
                                         "Failed writing sensor snapshot payload");
        }
    }

    std::filesystem::rename(tmp_path, file_path, ec);
    if (ec) {
        (void)std::filesystem::remove(tmp_path, ec);
        return core::Status::failure(core::ErrorCode::InternalError,
                                     "Failed atomic rename of sensor snapshot file");
    }
    return core::Status::success();
}

core::Result<std::vector<UniversalSensorDescriptor>> SensorRegistryFileStore::load(
    const std::filesystem::path& file_path) const {
    if (file_path.empty()) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Sensor snapshot path must be non-empty");
    }
    std::ifstream ifs(file_path, std::ios::binary | std::ios::ate);
    if (!ifs.is_open()) {
        return core::Status::failure(core::ErrorCode::NotFound,
                                     "Sensor snapshot file not found: " +
                                         file_path.generic_string());
    }
    const std::ifstream::pos_type end_pos = ifs.tellg();
    if (end_pos <= 0 || static_cast<std::size_t>(end_pos) > max_bytes_) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Sensor snapshot file empty or exceeds max_bytes");
    }
    const auto byte_count = static_cast<std::size_t>(end_pos);
    ifs.seekg(0, std::ios::beg);
    std::vector<std::uint8_t> bytes(byte_count);
    ifs.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(byte_count));
    if (!ifs.good()) {
        return core::Status::failure(core::ErrorCode::InternalError,
                                     "Failed reading sensor snapshot file");
    }
    return SensorBinaryCodec::deserialize_registry_snapshot(bytes);
}

} // namespace firevision::sensors
