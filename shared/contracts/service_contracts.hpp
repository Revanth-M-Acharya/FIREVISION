#ifndef FIREVISION_CONTRACTS_SERVICE_CONTRACTS_HPP
#define FIREVISION_CONTRACTS_SERVICE_CONTRACTS_HPP

#include "contract_metadata.hpp"

namespace firevision::contracts {

inline constexpr ContractVersion kBuildingStateContractVersion{1U, 0U, 0U};
inline constexpr ContractVersion kLoggerContractVersion{1U, 0U, 0U};
inline constexpr ContractVersion kHealthMonitorContractVersion{1U, 0U, 0U};
inline constexpr ContractVersion kConfigurationContractVersion{1U, 0U, 0U};
inline constexpr ContractVersion kIpcContractVersion{1U, 0U, 0U};

} // namespace firevision::contracts

#endif // FIREVISION_CONTRACTS_SERVICE_CONTRACTS_HPP
