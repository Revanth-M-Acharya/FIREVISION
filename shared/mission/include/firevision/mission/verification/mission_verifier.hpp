#ifndef FIREVISION_MISSION_VERIFICATION_MISSION_VERIFIER_HPP
#define FIREVISION_MISSION_VERIFICATION_MISSION_VERIFIER_HPP

#include <string>
#include <vector>

namespace firevision::mission::verification {

struct MissionVerificationReport {
    bool determinism_passed{false};
    bool dag_acyclic_passed{false};
    bool lifecycle_fsm_passed{false};
    bool advisory_only_passed{false};
    bool replay_roundtrip_passed{false};
    std::vector<std::string> failures{};

    [[nodiscard]] bool all_passed() const noexcept {
        return determinism_passed && dag_acyclic_passed && lifecycle_fsm_passed &&
               advisory_only_passed && replay_roundtrip_passed && failures.empty();
    }
};

class MissionVerifier final {
public:
    [[nodiscard]] static MissionVerificationReport run_all();
};

} // namespace firevision::mission::verification

#endif // FIREVISION_MISSION_VERIFICATION_MISSION_VERIFIER_HPP
