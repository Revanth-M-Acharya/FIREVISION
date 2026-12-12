#include "firevision/simulation/humans/human_behavior_simulator.hpp"

#include <algorithm>
#include <cmath>
#include <queue>
#include <set>
#include <utility>

namespace firevision::simulation {

namespace {

bool contains_u64(const std::vector<std::uint64_t>& vec, std::uint64_t id) noexcept {
    return id != 0U && std::find(vec.begin(), vec.end(), id) != vec.end();
}

void add_visited(std::vector<std::uint64_t>& v, std::uint64_t room_id) {
    if (room_id != 0U && std::find(v.begin(), v.end(), room_id) == v.end()) {
        v.push_back(room_id);
    }
}

double dist_3d(const geometry::Point3D& a, const geometry::Point3D& b) noexcept {
    const double dx = a.x - b.x;
    const double dy = a.y - b.y;
    const double dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

} // namespace

SimulatedFacilityTopology build_topology_from_facility(
    const ScenarioFacilitySnapshot& facility) {
    SimulatedFacilityTopology topo{};
    topo.environment_tag = kSimulatedEnvironmentTag;

    std::map<std::uint64_t, double> floor_elevations;
    for (const auto& fl : facility.floors) {
        floor_elevations[fl.floor_id] = fl.elevation_m;
    }

    std::map<std::uint64_t, std::vector<std::uint64_t>> rooms_by_floor;
    for (const auto& rm : facility.rooms) {
        SimRoomNode node{};
        node.room_id = rm.room_id;
        node.floor_id = rm.floor_id;
        node.center = geometry::Point3D{
            (rm.min_x_m + rm.max_x_m) * 0.5,
            (rm.min_y_m + rm.max_y_m) * 0.5,
            floor_elevations.count(rm.floor_id) > 0U ? floor_elevations.at(rm.floor_id) : 0.0};
        node.is_exit = false;
        node.is_stairwell = false;
        topo.rooms[node.room_id] = node;
        rooms_by_floor[rm.floor_id].push_back(rm.room_id);
    }

    // Add horizontal corridor edges per floor
    std::uint64_t next_door_id = 50000U;
    for (auto& kv : rooms_by_floor) {
        auto& ids = kv.second;
        std::sort(ids.begin(), ids.end());
        for (std::size_t i = 0U; i + 1U < ids.size(); ++i) {
            const auto a = ids[i];
            const auto b = ids[i + 1U];
            const double d = std::max(2.0, dist_3d(topo.rooms[a].center, topo.rooms[b].center));
            const std::uint64_t did = next_door_id++;
            topo.edges.push_back(SimPortalEdge{a, b, did, d, true});
            topo.edges.push_back(SimPortalEdge{b, a, did, d, true});
        }
    }

    // Add stairwell vertical edges across consecutive floors
    for (const auto& st : facility.staircases) {
        std::vector<std::uint64_t> stair_rooms;
        for (auto& kv : rooms_by_floor) {
            if (kv.first >= st.min_floor_id && kv.first <= st.max_floor_id && !kv.second.empty()) {
                const auto rid = kv.second.front();
                topo.rooms[rid].is_stairwell = true;
                stair_rooms.push_back(rid);
            }
        }
        for (std::size_t i = 0U; i + 1U < stair_rooms.size(); ++i) {
            const auto a = stair_rooms[i];
            const auto b = stair_rooms[i + 1U];
            topo.edges.push_back(SimPortalEdge{a, b, 0U, 9.5, true});
            topo.edges.push_back(SimPortalEdge{b, a, 0U, 9.5, true});
        }
    }

    // Add exit nodes wired to nearest rooms on matching floor
    for (const auto& ex : facility.exits) {
        const std::uint64_t ex_node_id = 900000ULL + ex.exit_id;
        SimRoomNode ex_node{};
        ex_node.room_id = ex_node_id;
        ex_node.floor_id = ex.floor_id;
        ex_node.center = ex.position;
        ex_node.is_exit = true;
        topo.rooms[ex_node_id] = ex_node;

        const auto fit = rooms_by_floor.find(ex.floor_id);
        if (fit != rooms_by_floor.end() && !fit->second.empty()) {
            std::uint64_t best_rm = fit->second.front();
            double best_d = dist_3d(topo.rooms[best_rm].center, ex.position);
            for (const auto rid : fit->second) {
                const double cand_d = dist_3d(topo.rooms[rid].center, ex.position);
                if (cand_d < best_d) {
                    best_d = cand_d;
                    best_rm = rid;
                }
            }
            const double edge_d = std::max(2.0, best_d);
            const std::uint64_t did = 600000ULL + ex.exit_id;
            topo.edges.push_back(SimPortalEdge{best_rm, ex_node_id, did, edge_d, true});
            topo.edges.push_back(SimPortalEdge{ex_node_id, best_rm, did, edge_d, true});
        }
    }

    return topo;
}

HumanHazardInputs hazards_from_world_effects(const SimulationWorldEffectsSnapshot& effects) {
    HumanHazardInputs out{};
    out.environment_tag = kSimulatedEnvironmentTag;
    for (const auto& kv : effects.room_effects) {
        RoomHazardObservation obs{};
        obs.room_id = kv.first;
        obs.has_fire = kv.second.has_active_fire || kv.second.flashover_occurred;
        obs.smoke_density_ratio = kv.second.smoke_density_ratio;
        obs.temperature_c = kv.second.flashover_occurred
                                ? 680.0
                                : (kv.second.has_active_fire ? 140.0 + kv.second.fire_intensity_kw * 0.1 : 22.0);
        obs.toxic_gas_ppm = kv.second.gas_ppm;
        out.room_hazards[kv.first] = obs;
    }
    out.door_open_overrides = effects.door_open_states;
    out.collapsed_agent_ids = effects.collapsed_occupant_ids;
    out.mayday_firefighter_ids = effects.mayday_firefighter_ids;
    return out;
}

HumanBehaviorSimulator::HumanBehaviorSimulator(std::string simulator_id,
                                               std::uint64_t start_time_ns,
                                               std::uint64_t seed)
    : id_(std::move(simulator_id)),
      seed_(seed),
      start_time_ns_(start_time_ns),
      prng_(seed),
      sim_clock_(id_ + "-clock", start_time_ns, time::ClockDomain::Steady) {
    topology_.environment_tag = kSimulatedEnvironmentTag;
}

void HumanBehaviorSimulator::attach_event_bus(events::EventBus* bus) noexcept {
    std::lock_guard<std::mutex> lk(mutex_);
    event_bus_ = bus;
}

void HumanBehaviorSimulator::set_topology(SimulatedFacilityTopology topology) {
    std::lock_guard<std::mutex> lk(mutex_);
    topology.environment_tag = kSimulatedEnvironmentTag;
    topology_ = std::move(topology);
}

core::Status HumanBehaviorSimulator::init_from_facility(
    const ScenarioFacilitySnapshot& facility) {
    if (facility.environment_tag != kSimulatedEnvironmentTag) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Facility snapshot must have SIMULATED tag");
    }
    SimulatedFacilityTopology topo = build_topology_from_facility(facility);

    std::lock_guard<std::mutex> lk(mutex_);
    topology_ = std::move(topo);
    agents_.clear();
    initial_agents_.clear();

    std::uint64_t next_id = 1U;
    for (const auto& occ : facility.initial_occupants) {
        const std::uint32_t cnt = std::max<std::uint32_t>(1U, occ.count);
        for (std::uint32_t i = 0U; i < cnt; ++i) {
            SimulatedAgentState ag{};
            ag.agent_id = next_id++;
            ag.role = occ.role;
            ag.floor_id = occ.floor_id;
            ag.room_id = occ.room_id;
            ag.position = occ.position;
            ag.mobility_factor = std::clamp(occ.mobility_factor, 0.1, 1.5);
            ag.speed_mps = sensors::baseline_evacuation_speed_m_per_s(occ.role) *
                           ag.mobility_factor;
            ag.behavior = HumanBehaviorKind::Walking;
            add_visited(ag.visited_rooms, occ.room_id);
            ag.environment_tag = kSimulatedEnvironmentTag;
            agents_.emplace(ag.agent_id, ag);
            initial_agents_.emplace(ag.agent_id, ag);
        }
    }

    for (const auto& ff : facility.initial_firefighters) {
        SimulatedAgentState ag{};
        ag.agent_id = 10000ULL + ff.firefighter_id;
        ag.role = sensors::TrackedPersonRole::Firefighter;
        ag.responder_mode = ff.initial_behavior;
        ag.floor_id = ff.entry_floor_id;
        ag.room_id = ff.entry_room_id;
        ag.position = ff.entry_position;
        ag.scba_pressure_bar = ff.initial_scba_bar;
        ag.speed_mps = sensors::baseline_evacuation_speed_m_per_s(ag.role);
        ag.behavior = (ff.initial_behavior == SimulatedResponderBehavior::Staging ||
                       ff.initial_behavior == SimulatedResponderBehavior::Idle)
                          ? HumanBehaviorKind::Waiting
                          : HumanBehaviorKind::FirefighterSearchPattern;
        add_visited(ag.visited_rooms, ff.entry_room_id);
        ag.environment_tag = kSimulatedEnvironmentTag;
        agents_.emplace(ag.agent_id, ag);
        initial_agents_.emplace(ag.agent_id, ag);
    }

    return core::Status::success();
}

core::Status HumanBehaviorSimulator::add_agent(SimulatedAgentState agent) {
    if (agent.agent_id == 0U || agent.environment_tag != kSimulatedEnvironmentTag) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Agent must have non-zero ID and SIMULATED tag");
    }
    std::lock_guard<std::mutex> lk(mutex_);
    if (agents_.find(agent.agent_id) != agents_.end()) {
        return core::Status::failure(core::ErrorCode::AlreadyExists, "Duplicate agent_id");
    }
    add_visited(agent.visited_rooms, agent.room_id);
    if (agent.speed_mps <= 0.0) {
        agent.speed_mps = sensors::baseline_evacuation_speed_m_per_s(agent.role) *
                          std::max(0.1, agent.mobility_factor);
    }
    agents_.emplace(agent.agent_id, agent);
    initial_agents_.emplace(agent.agent_id, agent);
    return core::Status::success();
}

void HumanBehaviorSimulator::step(double dt_seconds, const HumanHazardInputs& hazards) {
    if (!std::isfinite(dt_seconds) || dt_seconds <= 0.0) {
        return;
    }

    std::lock_guard<std::mutex> lk(mutex_);
    const std::uint64_t next_ns =
        sim_clock_.now().nanoseconds() +
        static_cast<std::uint64_t>(std::llround(dt_seconds * 1'000'000'000.0));
    sim_clock_.set_time(time::Timestamp(next_ns, time::ClockDomain::Steady));
    const double elapsed_s =
        static_cast<double>(next_ns - start_time_ns_) / 1'000'000'000.0;

    // Census of active agents per room & lookup of vulnerable/collapsed agents
    std::map<std::uint64_t, std::vector<std::uint64_t>> room_roster;
    std::map<std::uint64_t, bool> room_has_moving_crowd;
    for (auto& kv : agents_) {
        auto& ag = kv.second;
        if (contains_u64(hazards.collapsed_agent_ids, ag.agent_id)) {
            ag.collapsed = true;
        }
        if (ag.role == sensors::TrackedPersonRole::Firefighter &&
            contains_u64(hazards.mayday_firefighter_ids, ag.agent_id)) {
            ag.mayday = true;
            ag.trapped = true;
        }
        if (!ag.evacuated) {
            room_roster[ag.room_id].push_back(ag.agent_id);
        }
    }

    congested_room_count_ = 0U;
    crowd_room_count_ = 0U;
    std::map<std::uint64_t, std::size_t> room_flow_budget;
    for (const auto& kv : room_roster) {
        const auto rid = kv.first;
        const auto pop = kv.second.size();
        const auto nit = topology_.rooms.find(rid);
        const std::size_t door_thresh = nit != topology_.rooms.end() ? nit->second.door_congestion_threshold : 4U;
        const std::size_t stair_thresh = nit != topology_.rooms.end() ? nit->second.stair_congestion_threshold : 6U;
        const double flow_rate = nit != topology_.rooms.end() ? nit->second.door_flow_rate_per_s : 1.5;

        if (pop >= door_thresh || (nit != topology_.rooms.end() && nit->second.is_stairwell && pop >= stair_thresh)) {
            ++congested_room_count_;
        }
        if (pop >= 3U) {
            ++crowd_room_count_;
            room_has_moving_crowd[rid] = true;
        }
        const std::size_t max_pass = std::max<std::size_t>(
            1U, static_cast<std::size_t>(std::floor(flow_rate * dt_seconds + 0.5)));
        room_flow_budget[rid] = max_pass;
    }

    // Track which agent assists whom during this step
    std::set<std::uint64_t> assisted_victims;
    for (const auto& kv : agents_) {
        if (!kv.second.evacuated && kv.second.assisting_agent_id != 0U) {
            assisted_victims.insert(kv.second.assisting_agent_id);
        }
    }

    for (auto& kv : agents_) {
        auto& ag = kv.second;
        if (ag.evacuated) {
            continue;
        }

        const auto nit = topology_.rooms.find(ag.room_id);
        if (nit != topology_.rooms.end() && nit->second.is_exit) {
            ag.evacuated = true;
            ag.target_room_id = ag.room_id;
            if (ag.assisting_agent_id != 0U) {
                if (auto vit = agents_.find(ag.assisting_agent_id); vit != agents_.end()) {
                    vit->second.evacuated = true;
                    vit->second.collapsed = false;
                    vit->second.trapped = false;
                    vit->second.room_id = ag.room_id;
                    ++rescues_completed_;
                }
                ag.assisting_agent_id = 0U;
            }
            continue;
        }

        RoomHazardObservation rh{};
        if (const auto hit = hazards.room_hazards.find(ag.room_id); hit != hazards.room_hazards.end()) {
            rh = hit->second;
        }

        // Update firefighter physiology/SCBA or occupant health
        if (ag.role == sensors::TrackedPersonRole::Firefighter) {
            const double drain_bar = (ag.behavior == HumanBehaviorKind::RescueBehaviour ? 2.2 : 1.2) *
                                     (dt_seconds / 60.0);
            ag.scba_pressure_bar = std::max(0.0, ag.scba_pressure_bar - drain_bar);
            ag.heart_rate_bpm = std::clamp(
                92.0 + (rh.has_fire ? 35.0 : 12.0) + (ag.behavior == HumanBehaviorKind::RescueBehaviour ? 28.0 : 0.0),
                65.0, 200.0);
            ag.body_temperature_c = std::clamp(37.0 + (rh.has_fire ? 1.1 : 0.2), 36.5, 41.0);
            if (ag.mayday) {
                ag.behavior = HumanBehaviorKind::Waiting;
                continue;
            }
        } else {
            if (rh.smoke_density_ratio >= 0.40 || rh.toxic_gas_ppm >= 300.0 || rh.has_fire) {
                const double dmg = (rh.has_fire ? 3.0 : 0.8) * dt_seconds;
                ag.health_percent = std::max(0.0, ag.health_percent - dmg);
                ag.panic_level = std::clamp(ag.panic_level + 0.15 * dt_seconds, 0.0, 1.0);
            }
            if (ag.health_percent <= 15.0) {
                ag.collapsed = true;
            }
            if (ag.collapsed) {
                ag.behavior = HumanBehaviorKind::Waiting;
                continue;
            }
        }

        // Firefighter synthetic search & rescue decisions (no Phase 6 mission dispatching)
        if (ag.role == sensors::TrackedPersonRole::Firefighter) {
            if (ag.responder_mode == SimulatedResponderBehavior::Staging ||
                ag.responder_mode == SimulatedResponderBehavior::Idle) {
                ag.behavior = HumanBehaviorKind::Waiting;
                continue;
            }

            if (ag.assisting_agent_id == 0U) {
                for (const auto peer_id : room_roster[ag.room_id]) {
                    if (peer_id == ag.agent_id || assisted_victims.count(peer_id) > 0U) {
                        continue;
                    }
                    const auto& peer = agents_.at(peer_id);
                    if (!peer.evacuated && (peer.collapsed || peer.trapped ||
                                            sensors::is_vulnerable_role(peer.role))) {
                        ag.assisting_agent_id = peer_id;
                        assisted_victims.insert(peer_id);
                        break;
                    }
                }
            }

            if (ag.assisting_agent_id != 0U) {
                ag.behavior = HumanBehaviorKind::RescueBehaviour;
                if (auto vit = agents_.find(ag.assisting_agent_id); vit != agents_.end()) {
                    vit->second.behavior = HumanBehaviorKind::VictimAssistance;
                }
                if (auto next = shortest_safe_next_hop_locked(ag.room_id, false, false, true, 0U, hazards)) {
                    ag.target_room_id = *next;
                }
            } else {
                ag.behavior = HumanBehaviorKind::FirefighterSearchPattern;
                // Pick nearest unvisited room first
                std::uint64_t next_unvisited = 0U;
                for (const auto& rkv : topology_.rooms) {
                    if (!rkv.second.is_exit && !contains_u64(ag.visited_rooms, rkv.first)) {
                        next_unvisited = rkv.first;
                        break;
                    }
                }
                if (next_unvisited != 0U) {
                    if (auto next = shortest_safe_next_hop_locked(ag.room_id, false, false, false,
                                                                  next_unvisited, hazards)) {
                        ag.target_room_id = *next;
                    }
                } else if (auto next = shortest_safe_next_hop_locked(ag.room_id, false, false, true,
                                                                     0U, hazards)) {
                    ag.target_room_id = *next;
                }
            }
        } else {
            // Helper assignment for Security / Maintenance near vulnerable occupants
            if ((ag.role == sensors::TrackedPersonRole::Security ||
                 ag.role == sensors::TrackedPersonRole::Maintenance) &&
                ag.assisting_agent_id == 0U) {
                for (const auto peer_id : room_roster[ag.room_id]) {
                    if (peer_id == ag.agent_id || assisted_victims.count(peer_id) > 0U) {
                        continue;
                    }
                    const auto& peer = agents_.at(peer_id);
                    if (!peer.evacuated && (peer.collapsed || sensors::is_vulnerable_role(peer.role))) {
                        ag.assisting_agent_id = peer_id;
                        assisted_victims.insert(peer_id);
                        break;
                    }
                }
            }

            // Compute exit step avoiding fire & smoke
            auto safe_hop =
                shortest_safe_next_hop_locked(ag.room_id, true, true, true, 0U, hazards);
            if (!safe_hop) {
                // Fall back ignoring smoke if smoke blocks all exits
                safe_hop = shortest_safe_next_hop_locked(ag.room_id, true, false, true, 0U, hazards);
            }
            bool searching_alternate = false;
            if (!safe_hop) {
                // Fall back to any open passable neighbor or mark trapped
                const auto nbrs = neighbors_of_locked(ag.room_id, hazards);
                bool any_open = false;
                for (const auto& nb : nbrs) {
                    if (nb.open) {
                        any_open = true;
                        break;
                    }
                }
                if (!any_open) {
                    ag.trapped = true;
                    ag.behavior = rh.has_fire ? HumanBehaviorKind::Panic : HumanBehaviorKind::Waiting;
                    continue;
                }
                searching_alternate = true;
                for (const auto& nb : nbrs) {
                    if (nb.open) {
                        safe_hop = nb.next_room_id;
                        break;
                    }
                }
            }

            if (safe_hop) {
                ag.target_room_id = *safe_hop;
            }

            // Behavioral classification according to environment & congestion
            const std::size_t pop = room_roster[ag.room_id].size();
            const std::size_t door_thresh =
                nit != topology_.rooms.end() ? nit->second.door_congestion_threshold : 4U;
            const std::size_t stair_thresh =
                nit != topology_.rooms.end() ? nit->second.stair_congestion_threshold : 6U;
            const bool in_stair = nit != topology_.rooms.end() && nit->second.is_stairwell;

            if (ag.assisting_agent_id != 0U) {
                ag.behavior = HumanBehaviorKind::Helping;
                if (auto vit = agents_.find(ag.assisting_agent_id); vit != agents_.end()) {
                    vit->second.behavior = HumanBehaviorKind::VictimAssistance;
                }
            } else if (assisted_victims.count(ag.agent_id) > 0U) {
                ag.behavior = HumanBehaviorKind::VictimAssistance;
            } else if (rh.has_fire) {
                ag.behavior = HumanBehaviorKind::AvoidingFire;
                ag.panic_level = std::clamp(ag.panic_level + 0.25, 0.0, 1.0);
            } else if (in_stair && pop >= stair_thresh) {
                ag.behavior = HumanBehaviorKind::StairCongestion;
            } else if (pop >= door_thresh) {
                ag.behavior = HumanBehaviorKind::DoorCongestion;
            } else if (rh.smoke_density_ratio >= 0.20) {
                if ((ag.role == sensors::TrackedPersonRole::Visitor ||
                     ag.role == sensors::TrackedPersonRole::Child) &&
                    prng_.next_unit_double() < 0.35) {
                    ag.behavior = HumanBehaviorKind::Confusion;
                } else {
                    ag.behavior = HumanBehaviorKind::AvoidingSmoke;
                }
            } else if (ag.panic_level >= 0.65) {
                ag.behavior = HumanBehaviorKind::Running;
            } else if (room_has_moving_crowd[ag.room_id] &&
                       (ag.role == sensors::TrackedPersonRole::Visitor ||
                        ag.role == sensors::TrackedPersonRole::Child)) {
                ag.behavior = HumanBehaviorKind::FollowingCrowd;
            } else if (pop >= 3U) {
                ag.behavior = HumanBehaviorKind::CrowdFormation;
            } else if (searching_alternate) {
                ag.behavior = HumanBehaviorKind::Searching;
            } else {
                ag.behavior = HumanBehaviorKind::Walking;
            }
        }

        // Physical advancement toward target_room_id gated by speed & congestion
        if (ag.target_room_id == 0U || ag.target_room_id == ag.room_id) {
            continue;
        }
        double edge_len = 8.0;
        bool edge_open = false;
        for (const auto& nb : neighbors_of_locked(ag.room_id, hazards)) {
            if (nb.next_room_id == ag.target_room_id && nb.open) {
                edge_len = nb.edge_distance_m;
                edge_open = true;
                break;
            }
        }
        if (!edge_open) {
            ag.behavior = HumanBehaviorKind::Searching;
            continue;
        }

        double mult = 1.0;
        switch (ag.behavior) {
            case HumanBehaviorKind::Running:
            case HumanBehaviorKind::AvoidingFire:
                mult = 1.35;
                break;
            case HumanBehaviorKind::AvoidingSmoke:
                mult = 0.65;
                break;
            case HumanBehaviorKind::DoorCongestion:
            case HumanBehaviorKind::StairCongestion:
                mult = 0.40;
                break;
            case HumanBehaviorKind::Confusion:
                mult = 0.30;
                break;
            case HumanBehaviorKind::Helping:
            case HumanBehaviorKind::VictimAssistance:
            case HumanBehaviorKind::RescueBehaviour:
                mult = 0.70;
                break;
            case HumanBehaviorKind::Waiting:
                mult = 0.0;
                break;
            default:
                mult = 1.0;
                break;
        }
        const double step_dist = ag.speed_mps * mult * dt_seconds;
        ag.distance_progress_m += step_dist;

        if (ag.distance_progress_m >= edge_len) {
            auto& budget = room_flow_budget[ag.room_id];
            if (budget > 0U || ag.role == sensors::TrackedPersonRole::Firefighter) {
                if (ag.role != sensors::TrackedPersonRole::Firefighter && budget > 0U) {
                    --budget;
                }
                const std::uint64_t prev_room = ag.room_id;
                ag.room_id = ag.target_room_id;
                ag.distance_progress_m = 0.0;
                add_visited(ag.visited_rooms, ag.room_id);
                if (const auto rnit = topology_.rooms.find(ag.room_id);
                    rnit != topology_.rooms.end()) {
                    ag.floor_id = rnit->second.floor_id;
                    ag.position = rnit->second.center;
                    if (rnit->second.is_exit) {
                        ag.evacuated = true;
                    }
                }
                ++room_transitions_count_;
                emit_movement_bus_locked(ag, prev_room, elapsed_s);

                // Sync rescued/assisted victim along with helper/rescuer
                if (ag.assisting_agent_id != 0U) {
                    if (auto vit = agents_.find(ag.assisting_agent_id); vit != agents_.end()) {
                        vit->second.room_id = ag.room_id;
                        vit->second.floor_id = ag.floor_id;
                        vit->second.position = ag.position;
                        if (ag.evacuated) {
                            vit->second.evacuated = true;
                            vit->second.collapsed = false;
                            vit->second.trapped = false;
                            ++rescues_completed_;
                            ag.assisting_agent_id = 0U;
                        }
                    }
                }
            } else {
                // Held at doorway due to flow bottleneck
                ag.distance_progress_m = edge_len;
                ag.behavior = HumanBehaviorKind::DoorCongestion;
            }
        }
    }
}

VirtualEnvironmentStimulus HumanBehaviorSimulator::export_to_stimulus(
    const VirtualEnvironmentStimulus& baseline) const {
    std::lock_guard<std::mutex> lk(mutex_);
    VirtualEnvironmentStimulus out = baseline;
    out.environment_tag = kSimulatedEnvironmentTag;

    for (auto& kv : out.rooms) {
        kv.second.occupant_count = 0U;
        kv.second.radar_targets = 0U;
        kv.second.motion_intensity = 0.0;
    }

    for (const auto& kv : agents_) {
        const auto& ag = kv.second;
        if (ag.evacuated) {
            continue;
        }
        if (ag.role == sensors::TrackedPersonRole::Firefighter) {
            auto& rf = out.responders[ag.agent_id];
            rf.firefighter_id = ag.agent_id;
            rf.scba_pressure_bar = ag.scba_pressure_bar;
            rf.heart_rate_bpm = ag.heart_rate_bpm;
            rf.body_temperature_c = ag.body_temperature_c;
            rf.mayday_active = ag.mayday;
            auto& room = out.rooms[ag.room_id];
            room.room_id = ag.room_id;
            room.floor_id = ag.floor_id;
            room.radar_targets += 1U;
            room.motion_intensity = std::max(room.motion_intensity, 0.8);
        } else {
            auto& room = out.rooms[ag.room_id];
            room.room_id = ag.room_id;
            room.floor_id = ag.floor_id;
            room.occupant_count += 1U;
            room.radar_targets += 1U;
            const double motion = ag.collapsed
                                      ? 0.05
                                      : (ag.behavior == HumanBehaviorKind::Running ? 1.0 : 0.65);
            room.motion_intensity = std::max(room.motion_intensity, motion);
        }
    }

    return out;
}

void HumanBehaviorSimulator::reset() {
    std::lock_guard<std::mutex> lk(mutex_);
    prng_ = DeterministicPrng(seed_);
    sim_clock_.set_time(time::Timestamp(start_time_ns_, time::ClockDomain::Steady));
    agents_ = initial_agents_;
    room_transitions_count_ = 0U;
    rescues_completed_ = 0U;
    congested_room_count_ = 0U;
    crowd_room_count_ = 0U;
}

std::optional<SimulatedAgentState> HumanBehaviorSimulator::find_agent(
    std::uint64_t agent_id) const {
    std::lock_guard<std::mutex> lk(mutex_);
    const auto it = agents_.find(agent_id);
    if (it == agents_.end()) {
        return std::nullopt;
    }
    return it->second;
}

std::vector<SimulatedAgentState> HumanBehaviorSimulator::agents() const {
    std::lock_guard<std::mutex> lk(mutex_);
    std::vector<SimulatedAgentState> out;
    out.reserve(agents_.size());
    for (const auto& kv : agents_) {
        out.push_back(kv.second);
    }
    return out;
}

HumanBehaviorMetrics HumanBehaviorSimulator::metrics() const {
    std::lock_guard<std::mutex> lk(mutex_);
    HumanBehaviorMetrics m{};
    m.total_agents = agents_.size();
    double panic_sum = 0.0;
    for (const auto& kv : agents_) {
        const auto& ag = kv.second;
        if (ag.evacuated) {
            ++m.evacuated_count;
        } else {
            ++m.active_inside_count;
        }
        if (ag.collapsed) {
            ++m.collapsed_count;
        }
        if (ag.trapped) {
            ++m.trapped_count;
        }
        panic_sum += ag.panic_level;
        ++m.behavior_histogram[ag.behavior];
    }
    m.average_panic_level =
        agents_.empty() ? 0.0 : panic_sum / static_cast<double>(agents_.size());
    m.congested_room_count = congested_room_count_;
    m.crowd_room_count = crowd_room_count_;
    m.room_transitions_count = room_transitions_count_;
    m.rescues_completed = rescues_completed_;
    m.bus_published_count = bus_published_count_;
    return m;
}

time::Timestamp HumanBehaviorSimulator::simulation_time() const noexcept {
    return sim_clock_.now();
}

double HumanBehaviorSimulator::elapsed_seconds() const noexcept {
    const std::uint64_t now_ns = sim_clock_.now().nanoseconds();
    if (now_ns <= start_time_ns_) {
        return 0.0;
    }
    return static_cast<double>(now_ns - start_time_ns_) / 1'000'000'000.0;
}

bool HumanBehaviorSimulator::is_door_open_locked(
    std::uint64_t door_id,
    bool edge_default_open,
    const HumanHazardInputs& hazards) const noexcept {
    if (door_id != 0U) {
        if (const auto dit = hazards.door_open_overrides.find(door_id);
            dit != hazards.door_open_overrides.end()) {
            return dit->second;
        }
    }
    return edge_default_open;
}

std::vector<HumanBehaviorSimulator::NeighborChoice> HumanBehaviorSimulator::neighbors_of_locked(
    std::uint64_t room_id,
    const HumanHazardInputs& hazards) const {
    std::vector<NeighborChoice> out;
    for (const auto& e : topology_.edges) {
        if (e.from_room_id == room_id) {
            out.push_back(NeighborChoice{
                e.to_room_id, e.distance_m, is_door_open_locked(e.door_id, e.open, hazards)});
        }
    }
    return out;
}

std::optional<std::uint64_t> HumanBehaviorSimulator::shortest_safe_next_hop_locked(
    std::uint64_t from_room,
    bool prefer_avoid_fire,
    bool avoid_smoke,
    bool toward_exit,
    std::uint64_t explicit_goal_room,
    const HumanHazardInputs& hazards) const {
    if (topology_.rooms.find(from_room) == topology_.rooms.end()) {
        return std::nullopt;
    }
    if (toward_exit && topology_.rooms.at(from_room).is_exit) {
        return from_room;
    }
    if (!toward_exit && explicit_goal_room == from_room) {
        return from_room;
    }

    std::queue<std::uint64_t> q;
    std::map<std::uint64_t, std::uint64_t> parent;
    q.push(from_room);
    parent[from_room] = from_room;

    std::optional<std::uint64_t> found_goal;
    while (!q.empty()) {
        const std::uint64_t cur = q.front();
        q.pop();

        if ((toward_exit && topology_.rooms.count(cur) > 0U && topology_.rooms.at(cur).is_exit) ||
            (!toward_exit && cur == explicit_goal_room)) {
            found_goal = cur;
            break;
        }

        for (const auto& nb : neighbors_of_locked(cur, hazards)) {
            if (!nb.open || parent.find(nb.next_room_id) != parent.end()) {
                continue;
            }
            if (const auto hit = hazards.room_hazards.find(nb.next_room_id);
                hit != hazards.room_hazards.end()) {
                if (prefer_avoid_fire && hit->second.has_fire) {
                    continue;
                }
                if (avoid_smoke && hit->second.smoke_density_ratio >= 0.45) {
                    continue;
                }
            }
            parent[nb.next_room_id] = cur;
            q.push(nb.next_room_id);
        }
    }

    if (!found_goal) {
        return std::nullopt;
    }
    std::uint64_t step_node = *found_goal;
    while (parent[step_node] != from_room) {
        step_node = parent[step_node];
    }
    return step_node;
}

void HumanBehaviorSimulator::emit_movement_bus_locked(const SimulatedAgentState& agent,
                                                      std::uint64_t prev_room,
                                                      double elapsed_s) {
    if (event_bus_ == nullptr) {
        return;
    }
    const std::uint64_t ts_ns =
        start_time_ns_ + static_cast<std::uint64_t>(std::llround(elapsed_s * 1'000'000'000.0));
    const auto kind = agent.role == sensors::TrackedPersonRole::Firefighter
                          ? events::SupportedEventKind::FirefighterMoved
                          : events::SupportedEventKind::OccupantMoved;
    events::EventSource src{"firevision.simulation.human_behavior", id_, agent.agent_id};
    events::BusEvent ev = events::make_bus_event(
        kind, std::move(src), time::Timestamp(ts_ns, time::ClockDomain::Steady),
        agent.behavior == HumanBehaviorKind::Panic ? events::EventPriority::High
                                                   : events::EventPriority::Normal,
        std::string(to_string(agent.behavior)) + " from room " + std::to_string(prev_room) +
            " -> " + std::to_string(agent.room_id),
        agent.agent_id);
    ev.metadata.attributes.emplace_back("environment", kSimulatedEnvironmentTag);
    ev.metadata.attributes.emplace_back("behavior", to_string(agent.behavior));
    if (event_bus_->publish_event(std::move(ev)).accepted) {
        ++bus_published_count_;
    }
}

} // namespace firevision::simulation
