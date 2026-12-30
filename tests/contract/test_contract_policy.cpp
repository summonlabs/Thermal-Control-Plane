// Copyright 2026 Summon Software Labs.
// Licensed under the Apache License, Version 2.0.

#include "contract/plant.hpp"

TCPLANE_CASE(policy, limits_of_an_earlier_topology_give_no_headroom) {
    Plant plant;
    TCPLANE_CHECK(plant.start());
    TCPLANE_CHECK(plant.commission());
    TCPLANE_STATUS_OK(plant.runtime->advance_evidence_generation(
        EvidenceGeneration{1}, EvidenceGeneration{2}, TopologyGeneration{2}));
    TCPLANE_CHECK(plant.observe(kHall, 30000));
    TCPLANE_CHECK(plant.runtime->headroom().value().reason == HeadroomReason::GenerationMismatch);
    TCPLANE_CHECK(plant.runtime->mode() == ThermalMode::Degraded);

    TCPLANE_PHASE("their owner publishes them again");
    ThermalLimitSet limits = usual_limits(kHall);
    limits.generation = LimitGeneration{2};
    limits.topology_generation = TopologyGeneration{2};
    TCPLANE_STATUS_OK(plant.runtime->publish_limits(limits));
    TCPLANE_CHECK(plant.runtime->headroom().value().state == HeadroomState::Known);
}

TCPLANE_CASE(policy, no_part_of_a_policy_exceeds_the_whole) {
    ThermalPolicy policy = ThermalPolicy::baseline(PolicyId{1}, PolicyGeneration{1});
    policy.max_derate = BasisPoints::from_value_unchecked(10001);
    TCPLANE_STATUS_ERROR_CODE(validate_policy(policy), ErrorCode::POLICY_LIMIT_EXCEEDED);
    policy = ThermalPolicy::baseline(PolicyId{1}, PolicyGeneration{1});
    policy.allow_non_monotone_derating = true;
    policy.ladder[LimitKind::Shutdown] = BasisPoints::from_value_unchecked(20000);
    TCPLANE_STATUS_ERROR_CODE(validate_policy(policy), ErrorCode::POLICY_LIMIT_EXCEEDED);
}
