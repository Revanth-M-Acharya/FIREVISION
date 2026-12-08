#ifndef FIREVISION_ALGORITHMS_UTILITIES_IALGORITHM_VERIFIER_HPP
#define FIREVISION_ALGORITHMS_UTILITIES_IALGORITHM_VERIFIER_HPP

#include <string>

namespace firevision::algorithms::utilities {

class IAlgorithmVerifier {
public:
    virtual ~IAlgorithmVerifier() = default;
    [[nodiscard]] virtual bool verify_determinism(const std::string& algorithm_name) const = 0;
};

} // namespace firevision::algorithms::utilities

#endif // FIREVISION_ALGORITHMS_UTILITIES_IALGORITHM_VERIFIER_HPP
