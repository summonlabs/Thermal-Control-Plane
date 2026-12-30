// Thermal Control Plane — parts of the policy evaluation shared with the runtime.
// Copyright 2026 Summon Software Labs.
// Licensed under the Apache License, Version 2.0.

#ifndef THERMAL_CONTROL_PLANE_SRC_POLICY_INTERNAL_HPP
#define THERMAL_CONTROL_PLANE_SRC_POLICY_INTERNAL_HPP

#include "thermal_control_plane/headroom.hpp"
#include "thermal_control_plane/limits.hpp"
#include "thermal_control_plane/mode.hpp"

namespace thermal_control_plane::detail {

/// Headroom of one scope against limits of the current topology.
///
/// Limits that were published for another topology generation cannot be
/// compared with anything that is measured now. A zero generation skips the
/// comparison.
[[nodiscard]] ScopeHeadroom evaluate_current_headroom(const ThermalLimitSet* limits,
                                                      const ScopeEvidenceView& view,
                                                      TopologyGeneration topology_generation);

/// The defined threshold that caps the operating band of a mode.
struct ModeCeiling {
    bool defined = false;
    LimitKind basis = LimitKind::Advisory;
    Threshold limit{};
};

[[nodiscard]] ModeCeiling ceiling_for_mode(const ThermalLimitSet& limits, ThermalMode mode);

}  // namespace thermal_control_plane::detail

#endif  // THERMAL_CONTROL_PLANE_SRC_POLICY_INTERNAL_HPP
