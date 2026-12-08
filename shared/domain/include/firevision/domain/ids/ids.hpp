#ifndef FIREVISION_DOMAIN_IDS_IDS_HPP
#define FIREVISION_DOMAIN_IDS_IDS_HPP

#include "firevision/domain/ids/typed_id.hpp"

namespace firevision::domain::ids {

struct BuildingTag { static constexpr const char* kPrefix = "BLD"; };
struct FloorTag { static constexpr const char* kPrefix = "FLR"; };
struct RoomTag { static constexpr const char* kPrefix = "ROM"; };
struct ZoneTag { static constexpr const char* kPrefix = "ZON"; };
struct SensorTag { static constexpr const char* kPrefix = "SNS"; };
struct OccupantTag { static constexpr const char* kPrefix = "OCC"; };
struct FirefighterTag { static constexpr const char* kPrefix = "FFR"; };
struct MissionTag { static constexpr const char* kPrefix = "MSN"; };
struct CommanderTag { static constexpr const char* kPrefix = "CMD"; };
struct IncidentTag { static constexpr const char* kPrefix = "INC"; };
struct HazardTag { static constexpr const char* kPrefix = "HZD"; };
struct ExitTag { static constexpr const char* kPrefix = "EXT"; };
struct StairTag { static constexpr const char* kPrefix = "STR"; };
struct ElevatorTag { static constexpr const char* kPrefix = "ELV"; };

using BuildingId = TypedId<BuildingTag>;       ///< Canonical building identifier.
using FloorId = TypedId<FloorTag>;             ///< Canonical floor identifier.
using RoomId = TypedId<RoomTag>;               ///< Canonical room identifier.
using ZoneId = TypedId<ZoneTag>;               ///< Canonical zone identifier.
using SensorId = TypedId<SensorTag>;           ///< Canonical sensor identifier.
using OccupantId = TypedId<OccupantTag>;       ///< Canonical occupant identifier.
using FirefighterId = TypedId<FirefighterTag>; ///< Canonical firefighter/responder identifier.
using MissionId = TypedId<MissionTag>;         ///< Canonical mission identifier.
using CommanderId = TypedId<CommanderTag>;     ///< Canonical incident commander identifier.
using IncidentId = TypedId<IncidentTag>;       ///< Canonical incident identifier.
using HazardId = TypedId<HazardTag>;           ///< Canonical hazard identifier.
using ExitId = TypedId<ExitTag>;               ///< Canonical exit identifier.
using StairId = TypedId<StairTag>;             ///< Canonical staircase identifier.
using ElevatorId = TypedId<ElevatorTag>;       ///< Canonical elevator identifier.

} // namespace firevision::domain::ids

#endif // FIREVISION_DOMAIN_IDS_IDS_HPP
