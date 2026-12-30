// Copyright 2026 Summon Software Labs.
// Licensed under the Apache License, Version 2.0.

#include "contract/plant.hpp"

TCPLANE_CASE(audit, every_change_of_the_mode_is_recorded) {
    Plant plant;
    TCPLANE_CHECK(plant.start());
    TCPLANE_STATUS_OK(plant.runtime->install_policy(
        ThermalPolicy::baseline(PolicyId{1}, PolicyGeneration{1}), PolicyGeneration{}));
    TCPLANE_CHECK_EQ(plant.transitions(), std::size_t{0});
    TCPLANE_PHASE("limits without evidence degrade the facility");
    TCPLANE_STATUS_OK(plant.runtime->publish_limits(usual_limits(kHall)));
    TCPLANE_CHECK(plant.runtime->mode() == ThermalMode::Degraded);
    TCPLANE_CHECK_EQ(plant.transitions(), std::size_t{1});
    TCPLANE_PHASE("a baseline with a tripped protection is an emergency");
    TCPLANE_STATUS_OK(plant.runtime->declare_interlock_baseline(
        plant.runtime->topology_generation(), {plant.interlock(1, InterlockClass::Safety)}));
    TCPLANE_CHECK(plant.runtime->mode() == ThermalMode::Emergency);
    TCPLANE_CHECK_EQ(plant.transitions(), std::size_t{2});
    TCPLANE_STATUS_OK(plant.runtime->apply_interlock(plant.interlock(2, InterlockClass::Isolation)));
    TCPLANE_CHECK(plant.runtime->mode() == ThermalMode::Isolated);
    TCPLANE_CHECK_EQ(plant.transitions(), std::size_t{3});
    const AuditRecord last = plant.runtime->audit_tail(1).at(0);
    TCPLANE_CHECK(last.kind == AuditKind::ModeTransition);
    TCPLANE_CHECK(last.mode == ThermalMode::Isolated);
}
