// Copyright 2026 Summon Software Labs.
// Licensed under the Apache License, Version 2.0.

#include "contract/plant.hpp"

namespace {

/// Gates that complete with one favourable observation.
ThermalPolicy quick(bool automatic_exit) {
    ThermalPolicy policy = ThermalPolicy::baseline(PolicyId{1}, PolicyGeneration{1});
    policy.recovery_dwell = Duration::from_millis_unchecked(0);
    policy.recovery_min_observations = 1;
    policy.allow_automatic_isolation_exit = automatic_exit;
    return policy;
}

}  // namespace

TCPLANE_CASE(isolation, an_operator_isolates_whatever_the_exit_policy_is) {
    Plant plant;
    TCPLANE_CHECK(plant.start());
    TCPLANE_CHECK(plant.commission({kHall}, quick(true)));
    TCPLANE_STATUS_OK(plant.runtime->set_administrative_mode(ThermalMode::Isolated, false,
                                                             plant.runtime->binding().value()));
    TCPLANE_CHECK(plant.runtime->mode() == ThermalMode::Isolated);

    TCPLANE_PHASE("the policy lets the runtime leave, one rung for each observation");
    for (int step = 0; step < 5; ++step) {
        plant.clock->advance(1);
        TCPLANE_CHECK(plant.observe(kHall, 30000));
        TCPLANE_CHECK(plant.runtime->mode() != ThermalMode::Isolated);
    }
    TCPLANE_CHECK(plant.runtime->mode() == ThermalMode::Normal);
    TCPLANE_CHECK(plant.runtime->administrative_mode() == ThermalMode::Normal);
}

TCPLANE_CASE(isolation, a_held_isolation_stays) {
    Plant plant;
    TCPLANE_CHECK(plant.start());
    TCPLANE_CHECK(plant.commission({kHall}, quick(true)));
    TCPLANE_STATUS_OK(plant.runtime->set_administrative_mode(ThermalMode::Isolated, true,
                                                             plant.runtime->binding().value()));
    for (int step = 0; step < 3; ++step) {
        plant.clock->advance(1);
        TCPLANE_CHECK(plant.observe(kHall, 30000));
        TCPLANE_CHECK(plant.runtime->mode() == ThermalMode::Isolated);
    }
}

TCPLANE_CASE(isolation, an_isolation_by_interlock_waits_for_the_operator) {
    Plant plant;
    TCPLANE_CHECK(plant.start());
    TCPLANE_CHECK(plant.commission({kHall}, quick(false)));
    TCPLANE_STATUS_OK(plant.runtime->apply_interlock(plant.interlock(1, InterlockClass::Isolation)));
    TCPLANE_CHECK(plant.runtime->mode() == ThermalMode::Isolated);
    plant.clock->advance(1);
    TCPLANE_STATUS_OK(plant.runtime->apply_interlock(
        plant.interlock(1, InterlockClass::Isolation, InterlockState::Cleared)));
    for (int step = 0; step < 4; ++step) {
        plant.clock->advance(1);
        TCPLANE_CHECK(plant.observe(kHall, 30000));
        TCPLANE_CHECK(plant.runtime->mode() == ThermalMode::Isolated);
    }
    TCPLANE_PHASE("the operator releases the facility");
    TCPLANE_STATUS_OK(plant.runtime->set_administrative_mode(ThermalMode::Normal, false,
                                                             plant.runtime->binding().value()));
    for (int step = 0; step < 5; ++step) {
        plant.clock->advance(1);
        TCPLANE_CHECK(plant.observe(kHall, 30000));
    }
    TCPLANE_CHECK(plant.runtime->mode() == ThermalMode::Normal);
}
